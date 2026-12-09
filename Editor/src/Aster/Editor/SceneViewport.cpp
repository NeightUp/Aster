#include "Aster/Editor/SceneViewport.h"
#include "Aster/Editor/ScenePicking.h"
#include "Aster/Scene/CameraComponent.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace Aster
{
	std::optional<UUID> SceneViewport::Pick(glm::vec2 coordinates) const
	{
		return PickSceneMesh(m_Meshes, GetViewProjection(), coordinates);
	}
	SceneViewport::~SceneViewport()
	{
		if (m_Color)
			m_Gui.UnregisterTexture(m_Image);
	}

	void SceneViewport::Update(const Scene& scene, const std::filesystem::path& root)
	{
		const auto canonical = std::filesystem::canonical(root);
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
			preview->SetEnvironment(environment ? environment->Map.get() : nullptr,
									environment ? environment->Intensity : 1,
									environment ? environment->RotationRadians : 0, textures.get());
		}
		const bool first = m_Meshes.empty() && !meshes.empty();
		m_Meshes = std::move(meshes);
		if (first)
			FrameAll();
		m_CurrentEnvironment = std::move(textures);
		m_EnvironmentIntensity = environment ? environment->Intensity : 1;
		m_EnvironmentRotation = environment ? environment->RotationRadians : 0;
	}

	void SceneViewport::Resize(uint32_t width, uint32_t height)
	{
		if (!width || !height || width > 4096 || height > 4096)
			throw std::invalid_argument("Viewport dimensions must be in [1,4096]");
		if (m_Color && m_Color->getDesc().width == width && m_Color->getDesc().height == height)
			return;
		nvrhi::TextureDesc desc;
		desc.setWidth(width)
			.setHeight(height)
			.setFormat(nvrhi::Format::RGBA8_UNORM)
			.setIsRenderTarget(true)
			.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
		auto color = m_Device->createTexture(desc);
		desc.setFormat(nvrhi::Format::RGBA16_FLOAT);
		auto hdr = m_Device->createTexture(desc);
		desc.setFormat(nvrhi::Format::D32).enableAutomaticStateTracking(nvrhi::ResourceStates::DepthWrite);
		auto depth = m_Device->createTexture(desc);
		if (!color || !hdr || !depth)
			throw std::runtime_error("Viewport image allocation failed");
		auto framebuffer =
			m_Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(hdr).setDepthAttachment(depth));
		auto displayFramebuffer = m_Device->createFramebuffer(nvrhi::FramebufferDesc().addColorAttachment(color));
		if (!framebuffer || !displayFramebuffer)
			throw std::runtime_error("Viewport framebuffer allocation failed");
		auto image = m_Gui.RegisterTexture(color);
		if (m_Color)
			m_Gui.UnregisterTexture(m_Image);
		m_Color = std::move(color);
		m_HDR = std::move(hdr);
		m_Depth = std::move(depth);
		m_Framebuffer = std::move(framebuffer);
		m_DisplayFramebuffer = std::move(displayFramebuffer);
		m_Image = image;
	}

	glm::vec3 SceneViewport::GetEye() const
	{
		return m_Center + m_Distance * glm::vec3(std::sin(m_Yaw) * std::cos(m_Pitch), std::sin(m_Pitch),
												 std::cos(m_Yaw) * std::cos(m_Pitch));
	}

	glm::mat4 SceneViewport::GetViewProjection() const
	{
		return GetProjection() * GetView();
	}

	glm::mat4 SceneViewport::GetView() const
	{
		return glm::lookAtRH(GetEye(), m_Center, glm::vec3(0, 1, 0));
	}

	glm::mat4 SceneViewport::GetProjection() const
	{
		CameraComponent camera;
		camera.NearClip = std::max(m_Distance * 0.001f, 0.00001f);
		camera.FarClip = std::max(m_Distance * 100, 100.0f);
		const float aspect =
			m_Color ? static_cast<float>(m_Color->getDesc().width) / static_cast<float>(m_Color->getDesc().height) : 1;
		return camera.GetProjection(aspect);
	}

	void SceneViewport::FrameAll()
	{
		if (m_Meshes.empty())
		{
			m_Center = {0, 0, 0};
			m_Distance = 5;
			return;
		}
		auto minimum = m_Meshes.front().Minimum, maximum = m_Meshes.front().Maximum;
		for (const auto& mesh : m_Meshes)
		{
			minimum = glm::min(minimum, mesh.Minimum);
			maximum = glm::max(maximum, mesh.Maximum);
		}
		const auto center = minimum * 0.5f + maximum * 0.5f;
		const float aspect =
			m_Color ? static_cast<float>(m_Color->getDesc().width) / static_cast<float>(m_Color->getDesc().height) : 1;
		const float distance = glm::length(maximum - center) * 3 / std::min(aspect, 1.0f);
		if (!std::isfinite(distance) || distance > 1e8f ||
			glm::any(glm::greaterThan(glm::abs(center), glm::vec3(1e8f))))
			throw std::invalid_argument("Scene bounds exceed editor camera range");
		m_Center = center;
		m_Distance = std::max(
			{distance, 0.1f, std::max({std::abs(center.x), std::abs(center.y), std::abs(center.z)}) * 0.00001f});
	}

	void SceneViewport::Navigate(glm::vec2 orbit, glm::vec2 pan, float zoom)
	{
		for (float value : {orbit.x, orbit.y, pan.x, pan.y, zoom})
			if (!std::isfinite(value))
				throw std::invalid_argument("Viewport navigation must be finite");
		m_Yaw = std::remainder(m_Yaw - orbit.x * 0.01f, 6.2831853f);
		m_Pitch = std::clamp(m_Pitch + orbit.y * 0.01f, -1.5f, 1.5f);
		m_Distance = std::clamp(m_Distance * std::exp(-std::clamp(zoom, -10.0f, 10.0f) * 0.15f), 0.01f, 1e8f);
		m_Distance = std::max(m_Distance,
							  std::max({std::abs(m_Center.x), std::abs(m_Center.y), std::abs(m_Center.z)}) * 0.00001f);
		const auto forward = glm::normalize(m_Center - GetEye());
		const auto right = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
		const auto up = glm::cross(right, forward);
		const float scale = m_Distance / static_cast<float>(m_Color ? m_Color->getDesc().height : 800);
		const auto center = m_Center + (-pan.x * right + pan.y * up) * scale;
		for (int channel = 0; channel < 3; ++channel)
			if (!std::isfinite(center[channel]))
				throw std::invalid_argument("Viewport pan must remain finite");
		if (glm::any(glm::greaterThan(glm::abs(center), glm::vec3(1e8f))))
			throw std::invalid_argument("Viewport pan exceeds editor range");
		m_Center = center;
		m_Distance = std::max(m_Distance,
							  std::max({std::abs(m_Center.x), std::abs(m_Center.y), std::abs(m_Center.z)}) * 0.00001f);
	}

	void SceneViewport::Draw(nvrhi::ICommandList* commands)
	{
		if (!m_Framebuffer)
			return;
		commands->clearTextureFloat(m_HDR, nvrhi::AllSubresources, nvrhi::Color(0.035f, 0.04f, 0.055f, 1));
		commands->clearDepthStencilTexture(m_Depth, nvrhi::AllSubresources, true, 1, false, 0);
		if (m_CurrentEnvironment)
			m_SkyRenderer.Draw(commands, m_Framebuffer, m_CurrentEnvironment->GetRadiance(), GetViewProjection(),
							   GetEye(), m_EnvironmentIntensity, m_EnvironmentRotation);
		std::map<const ModelAsset*, std::vector<MeshPreview::MeshInstance>> batches;
		for (const auto& mesh : m_Meshes)
			batches[mesh.Model.get()].push_back({mesh.MeshIndex, mesh.World});
		for (const auto& [model, instances] : batches)
			m_Models.at(model)->DrawMeshes(commands, m_Framebuffer, instances, GetViewProjection(), GetEye());
		m_ToneMapper.Draw(commands, m_HDR, m_DisplayFramebuffer);
	}
}
