#include "Aster/Renderer/SceneRenderer.h"
#include "Aster/Scene/ShadowCamera.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Aster
{
	bool SceneRenderer::Update(const Scene& scene, const std::filesystem::path& root)
	{
		const auto canonical = std::filesystem::canonical(root);
		const bool first = canonical != m_Root || m_Meshes.empty();
		if (canonical != m_Root)
		{
			auto assets = std::make_unique<SceneAssets>(canonical);
			m_Models.clear();
			m_Environments.clear();
			ClearScene();
			m_Assets = std::move(assets);
			m_Root = canonical;
		}
		auto meshes = m_Assets->Prepare(scene);
		auto environment = m_Assets->PrepareEnvironment(scene);
		auto lights = PrepareDirectionalLights(scene);
		auto settings = PrepareRenderSettings(scene);
		std::vector<glm::mat4> shadowMatrices;
		if (settings.ShadowsEnabled && !meshes.empty())
		{
			auto minimum = meshes.front().Minimum, maximum = meshes.front().Maximum;
			for (const auto& mesh : meshes)
			{
				minimum = glm::min(minimum, mesh.Minimum);
				maximum = glm::max(maximum, mesh.Maximum);
			}
			for (const auto& light : lights)
				shadowMatrices.push_back(FitDirectionalShadow(minimum, maximum, light.DirectionToLight));
			if (!m_Shadows)
			{
				auto shadows =
					m_Device->createTexture(nvrhi::TextureDesc()
												.setWidth(1024)
												.setHeight(1024)
												.setArraySize(4)
												.setDimension(nvrhi::TextureDimension::Texture2DArray)
												.setFormat(nvrhi::Format::D32)
												.setIsRenderTarget(true)
												.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource));
				if (!shadows)
					throw std::runtime_error("Scene shadow allocation failed");
				std::array<nvrhi::FramebufferHandle, MaxDirectionalLights> framebuffers;
				for (uint32_t layer = 0; layer < MaxDirectionalLights; ++layer)
				{
					framebuffers[layer] = m_Device->createFramebuffer(nvrhi::FramebufferDesc().setDepthAttachment(
						nvrhi::FramebufferAttachment(shadows).setSubresources(
							nvrhi::TextureSubresourceSet(0, 1, layer, 1))));
					if (!framebuffers[layer])
						throw std::runtime_error("Shadow framebuffer creation failed");
				}
				m_Shadows = std::move(shadows);
				m_ShadowFramebuffers = std::move(framebuffers);
			}
		}
		std::shared_ptr<EnvironmentTextures> textures;
		if (environment)
		{
			if (!m_EnvironmentBRDF)
				m_EnvironmentBRDF = EnvironmentTextures::CreateBRDF(m_Device);
			auto found = m_Environments.find(environment->Map);
			if (found == m_Environments.end())
				found =
					m_Environments
						.emplace(environment->Map,
								 std::make_shared<EnvironmentTextures>(m_Device, *environment->Map, m_EnvironmentBRDF))
						.first;
			textures = found->second;
		}
		for (const auto& mesh : meshes)
			if (!m_Models.contains(mesh.Model.get()))
				m_Models.emplace(mesh.Model.get(), std::make_unique<MeshPreview>(m_Device, *mesh.Model, false));
		for (auto& [model, preview] : m_Models)
		{
			(void)model;
			preview->SetDirectionalLights(lights);
			preview->SetShadows(shadowMatrices.empty() ? nullptr : m_Shadows.Get(), shadowMatrices);
			preview->SetEnvironment(environment ? environment->Map.get() : nullptr,
									environment ? environment->Intensity : 1,
									environment ? environment->RotationRadians : 0, textures.get());
		}
		m_Meshes = std::move(meshes);
		m_Settings = settings;
		m_ShadowMatrices = std::move(shadowMatrices);
		m_CurrentEnvironment = std::move(textures);
		m_EnvironmentIntensity = environment ? environment->Intensity : 1;
		m_EnvironmentRotation = environment ? environment->RotationRadians : 0;
		return first && !m_Meshes.empty();
	}

	void SceneRenderer::ClearScene()
	{
		m_Meshes.clear();
		m_CurrentEnvironment.reset();
		m_ShadowMatrices.clear();
		m_Settings = {};
	}

	void SceneRenderer::ReloadAssets()
	{
		ClearScene();
		m_Models.clear();
		m_Environments.clear();
		m_Assets.reset();
		m_Root.clear();
	}

	void SceneRenderer::Draw(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
							 const glm::mat4& viewProjection, glm::vec3 eye)
	{
		if (!commands || !framebuffer)
			throw std::invalid_argument("Scene rendering requires commands and a framebuffer");
		const auto& info = framebuffer->getFramebufferInfo();
		if (framebuffer->getDesc().colorAttachments.size() != 1 ||
			info.colorFormats[0] != nvrhi::Format::RGBA16_FLOAT || info.depthFormat != nvrhi::Format::D32 ||
			info.sampleCount != 1)
			throw std::invalid_argument("Scene rendering requires single-sample HDR color and D32 depth");
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
				if (!std::isfinite(viewProjection[column][row]))
					throw std::invalid_argument("Scene camera matrix must be finite");
		for (int channel = 0; channel < 3; ++channel)
			if (!std::isfinite(eye[channel]))
				throw std::invalid_argument("Scene camera position must be finite");
		double determinant = glm::determinant(glm::dmat4(viewProjection));
		if (!std::isfinite(determinant) || determinant == 0)
			throw std::invalid_argument("Scene camera matrix must be invertible");
		if (m_CurrentEnvironment)
			m_SkyRenderer.Draw(commands, framebuffer, m_CurrentEnvironment->GetRadiance(), viewProjection, eye,
							   m_EnvironmentIntensity, m_EnvironmentRotation);
		std::map<const ModelAsset*, std::vector<MeshPreview::MeshInstance>> batches;
		std::map<MeshPreview*, std::vector<MeshPreview::DrawItem>> opaque;
		struct TransparentItem
		{
			MeshPreview* Preview;
			MeshPreview::DrawItem Item;
		};
		std::vector<TransparentItem> transparent;
		size_t drawCount = 0;
		for (const auto& mesh : m_Meshes)
		{
			const MeshPreview::MeshInstance instance{mesh.MeshIndex, mesh.World};
			batches[mesh.Model.get()].push_back(instance);
			auto* preview = m_Models.at(mesh.Model.get()).get();
			auto items = preview->CollectDrawItems(std::span(&instance, 1), viewProjection);
			drawCount += items.size();
			if (drawCount > 100000)
				throw std::invalid_argument("Scene draw budget exceeded");
			for (auto& item : items)
				if (item.Blended)
					transparent.push_back({preview, std::move(item)});
				else
					opaque[preview].push_back(std::move(item));
		}
		if (!m_ShadowMatrices.empty())
		{
			commands->clearDepthStencilTexture(m_Shadows, nvrhi::AllSubresources, true, 1, false, 0);
			for (size_t layer = 0; layer < m_ShadowMatrices.size(); ++layer)
				for (const auto& [model, instances] : batches)
					m_Models.at(model)->DrawShadowMeshes(commands, m_ShadowFramebuffers[layer], instances,
														 m_ShadowMatrices[layer]);
		}
		const bool ambientEnabled = m_Settings.AmbientOcclusionEnabled && m_Settings.AmbientStrength > 0;
		if (!batches.empty() && ambientEnabled)
		{
			m_AmbientOcclusion.Resize(info.width, info.height);
			for (const auto& [model, instances] : batches)
			{
				(void)instances;
				m_Models.at(model)->SetAmbientOcclusion(m_AmbientOcclusion.GetTexture());
			}
			commands->clearDepthStencilTexture(m_AmbientOcclusion.GetDepth(), nvrhi::AllSubresources, true, 1, false,
											   0);
			for (const auto& [model, instances] : batches)
				m_Models.at(model)->DrawDepthMeshes(commands, m_AmbientOcclusion.GetDepthFramebuffer(), instances,
													viewProjection);
			m_AmbientOcclusion.Draw(commands, viewProjection, eye, m_Settings.AmbientRadius, m_Settings.AmbientBias,
									m_Settings.AmbientStrength);
		}
		else
			for (const auto& [model, instances] : batches)
			{
				(void)instances;
				m_Models.at(model)->SetAmbientOcclusion(nullptr);
			}
		for (const auto& [preview, items] : opaque)
			preview->DrawItems(commands, framebuffer, items, viewProjection, eye);
		// Preserve scene order for equal-depth centers, including across model assets.
		std::stable_sort(transparent.begin(), transparent.end(),
						 [](const auto& left, const auto& right) { return left.Item.Depth > right.Item.Depth; });
		for (const auto& entry : transparent)
			entry.Preview->DrawItems(commands, framebuffer, std::span(&entry.Item, 1), viewProjection, eye);
	}
}
