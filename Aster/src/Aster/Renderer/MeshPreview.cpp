#include "Aster/Renderer/MeshPreview.h"
#include "Aster/Assets/ImageMipChain.h"
#include "Aster/Renderer/CommandRecording.h"
#include "Aster/Renderer/DrawOrder.h"
#include "Aster/Renderer/EnvironmentTextures.h"
#include "Aster/Scene/CameraComponent.h"

#include <AsterMeshFragmentShader.h>
#include <AsterMeshVertexShader.h>
#include <AsterShadowFragmentShader.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace Aster
{

	namespace
	{
		struct DrawConstants
		{
			glm::mat4 Model{1};
		};
		struct MaterialConstants
		{
			glm::vec4 BaseColor{1};
			glm::vec4 Material{0, 1, 0, 0};
			glm::vec4 EmissiveNormalScale{0, 0, 0, 1};
			glm::vec4 AlphaOcclusion{0.5f, 0, 0, 1};
			std::array<glm::vec4, 5> UVTransform{};
			std::array<glm::vec4, 5> UVExtra{};
		};
		struct FrameConstants
		{
			glm::mat4 ViewProjection{1};
			glm::vec4 CameraPosition{0, 0, 5, 1};
			std::array<glm::vec4, MaxDirectionalLights> LightDirections{}, LightRadiance{};
			glm::vec4 LightCount{0};
			std::array<glm::mat4, MaxDirectionalLights> ShadowMatrices{};
			glm::vec4 ShadowInfo{0};
			glm::vec4 Environment{0, 1, 0, 1};
			glm::vec4 Specular{0};
			std::array<glm::vec4, 9> Diffuse{};
		};
		static_assert(sizeof(DrawConstants) == 64);
		static_assert(sizeof(MaterialConstants) == 224);
		static_assert(sizeof(FrameConstants) == 672);
		static_assert(std::is_standard_layout_v<MeshVertex>);
	}

	MeshPreview::MeshPreview(nvrhi::IDevice* device, const ModelAsset& model, bool useAssetHierarchy) : m_Device(device)
	{
		if (!device)
			throw std::invalid_argument("Mesh preview requires a device");
		m_VertexShader = device->createShader(
			nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Vertex).setDebugName("Aster mesh vertex"),
			AsterMeshVertexShader, sizeof(AsterMeshVertexShader));
		m_FragmentShader = device->createShader(
			nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Pixel).setDebugName("Aster mesh fragment"),
			AsterMeshFragmentShader, sizeof(AsterMeshFragmentShader));
		m_ShadowFragmentShader = device->createShader(
			nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Pixel).setDebugName("Aster shadow mask"),
			AsterShadowFragmentShader, sizeof(AsterShadowFragmentShader));
		auto attribute = [](const char* name, nvrhi::Format format, size_t offset)
		{
			return nvrhi::VertexAttributeDesc()
				.setName(name)
				.setFormat(format)
				.setOffset(static_cast<uint32_t>(offset))
				.setElementStride(static_cast<uint32_t>(sizeof(MeshVertex)));
		};
		const std::array attributes{
			attribute("POSITION", nvrhi::Format::RGB32_FLOAT, offsetof(MeshVertex, Position)),
			attribute("NORMAL", nvrhi::Format::RGB32_FLOAT, offsetof(MeshVertex, Normal)),
			attribute("COLOR", nvrhi::Format::RGBA32_FLOAT, offsetof(MeshVertex, Color)),
			attribute("TEXCOORD0", nvrhi::Format::RG32_FLOAT, offsetof(MeshVertex, TexCoords)),
			attribute("TEXCOORD1", nvrhi::Format::RG32_FLOAT, offsetof(MeshVertex, TexCoords) + sizeof(glm::vec2)),
			attribute("TANGENT", nvrhi::Format::RGBA32_FLOAT, offsetof(MeshVertex, Tangent))};
		m_InputLayout = device->createInputLayout(attributes.data(), static_cast<uint32_t>(attributes.size()));
		m_BindingLayout =
			device->createBindingLayout(nvrhi::BindingLayoutDesc()
											.setVisibility(nvrhi::ShaderType::AllGraphics)
											.setBindingOffsets(nvrhi::VulkanBindingOffsets()
																   .setConstantBufferOffset(0)
																   .setShaderResourceOffset(2)
																   .setSamplerOffset(11))
											.addItem(nvrhi::BindingLayoutItem::PushConstants(2, sizeof(DrawConstants)))
											.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(0))
											.addItem(nvrhi::BindingLayoutItem::ConstantBuffer(1))
											.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
											.addItem(nvrhi::BindingLayoutItem::Texture_SRV(1))
											.addItem(nvrhi::BindingLayoutItem::Texture_SRV(2))
											.addItem(nvrhi::BindingLayoutItem::Texture_SRV(3))
											.addItem(nvrhi::BindingLayoutItem::Texture_SRV(4))
											.addItem(nvrhi::BindingLayoutItem::Texture_SRV(5))
											.addItem(nvrhi::BindingLayoutItem::Texture_SRV(6))
											.addItem(nvrhi::BindingLayoutItem::Texture_SRV(7))
											.addItem(nvrhi::BindingLayoutItem::Texture_SRV(8))
											.addItem(nvrhi::BindingLayoutItem::Sampler(0))
											.addItem(nvrhi::BindingLayoutItem::Sampler(1))
											.addItem(nvrhi::BindingLayoutItem::Sampler(2))
											.addItem(nvrhi::BindingLayoutItem::Sampler(3))
											.addItem(nvrhi::BindingLayoutItem::Sampler(4))
											.addItem(nvrhi::BindingLayoutItem::Sampler(5)));
		m_ShadowLayout =
			device->createBindingLayout(nvrhi::BindingLayoutDesc()
											.setVisibility(nvrhi::ShaderType::All)
											.setBindingOffsets(nvrhi::VulkanBindingOffsets()
																   .setConstantBufferOffset(0)
																   .setShaderResourceOffset(2)
																   .setSamplerOffset(11))
											.addItem(nvrhi::BindingLayoutItem::PushConstants(2, sizeof(DrawConstants)))
											.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(0))
											.addItem(nvrhi::BindingLayoutItem::ConstantBuffer(1))
											.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
											.addItem(nvrhi::BindingLayoutItem::Sampler(0)));
		if (!m_VertexShader || !m_FragmentShader || !m_ShadowFragmentShader || !m_ShadowLayout || !m_InputLayout ||
			!m_BindingLayout)
			throw std::runtime_error("Mesh preview shader/layout creation failed");
		m_FrameConstants = device->createBuffer(nvrhi::BufferDesc()
													.setByteSize(sizeof(FrameConstants))
													.setIsConstantBuffer(true)
													.setIsVolatile(true)
													.setMaxVersions(16)
													.setDebugName("Aster frame constants"));
		if (!m_FrameConstants)
			throw std::runtime_error("Frame constant buffer creation failed");
		auto commands = device->createCommandList();
		if (!commands)
			throw std::runtime_error("Mesh upload command list creation failed");
		CommandRecording recording(device, commands);
		size_t textureBytes = 0;
		auto uploadImage = [&](const ImagePixels& pixels, ImageColorSpace colorSpace)
		{
			uint64_t bytes = static_cast<uint64_t>(pixels.Width) * pixels.Height * 4;
			if (!pixels.Width || !pixels.Height || pixels.Width > 16384 || pixels.Height > 16384 ||
				bytes != pixels.RGBA.size() || bytes > 256 * 1024 * 1024 - textureBytes)
				throw std::invalid_argument("Invalid or oversized preview image");
			textureBytes += static_cast<size_t>(bytes);
			auto levels = BuildImageMipChain(pixels, colorSpace);
			for (size_t level = 1; level < levels.size(); ++level)
			{
				if (levels[level].RGBA.size() > 256 * 1024 * 1024 - textureBytes)
					throw std::invalid_argument("Preview mip budget exceeded");
				textureBytes += levels[level].RGBA.size();
			}
			nvrhi::TextureDesc desc;
			desc.setWidth(pixels.Width)
				.setHeight(pixels.Height)
				.setMipLevels(static_cast<uint32_t>(levels.size()))
				.setFormat(colorSpace == ImageColorSpace::SRGB ? nvrhi::Format::SRGBA8_UNORM
															   : nvrhi::Format::RGBA8_UNORM)
				.setDebugName("Aster material image")
				.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
			auto image = device->createTexture(desc);
			if (!image)
				throw std::runtime_error("GPU preview texture allocation failed");
			for (size_t level = 0; level < levels.size(); ++level)
				commands->writeTexture(image, 0, static_cast<uint32_t>(level), levels[level].RGBA.data(),
									   static_cast<size_t>(levels[level].Width) * 4);
			m_Textures.push_back(std::move(image));
			return m_Textures.size() - 1;
		};
		uploadImage(ImagePixels{1, 1, {255, 255, 255, 255}}, ImageColorSpace::Linear);
		m_BlackEnvironment =
			device->createTexture(nvrhi::TextureDesc()
									  .setWidth(1)
									  .setHeight(1)
									  .setDimension(nvrhi::TextureDimension::TextureCube)
									  .setArraySize(6)
									  .setFormat(nvrhi::Format::RGBA16_FLOAT)
									  .setDebugName("Aster black environment fallback")
									  .enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource));
		if (!m_BlackEnvironment)
			throw std::runtime_error("Environment fallback allocation failed");
		const uint16_t black[4]{0, 0, 0, 0x3c00};
		for (uint32_t face = 0; face < 6; ++face)
			commands->writeTexture(m_BlackEnvironment, face, 0, black, sizeof(black));
		m_Specular = m_BlackEnvironment;
		m_BRDF = m_Textures[0];
		m_AmbientTexture = m_Textures[0];
		m_EmptyShadows =
			device->createTexture(nvrhi::TextureDesc()
									  .setWidth(1)
									  .setHeight(1)
									  .setArraySize(4)
									  .setDimension(nvrhi::TextureDimension::Texture2DArray)
									  .setFormat(nvrhi::Format::D32)
									  .setIsRenderTarget(true)
									  .enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource));
		if (!m_EmptyShadows)
			throw std::runtime_error("Shadow fallback allocation failed");
		commands->clearDepthStencilTexture(m_EmptyShadows, nvrhi::AllSubresources, true, 1, false, 0);
		m_Shadows = m_EmptyShadows;
		std::map<std::pair<size_t, ImageColorSpace>, size_t> imageCache;
		m_Samplers.push_back(device->createSampler(nvrhi::SamplerDesc()));
		auto address = [](int mode)
		{
			if (mode == 10497)
				return nvrhi::SamplerAddressMode::Wrap;
			if (mode == 33648)
				return nvrhi::SamplerAddressMode::Mirror;
			if (mode == 33071)
				return nvrhi::SamplerAddressMode::Clamp;
			throw std::invalid_argument("Unsupported glTF sampler address mode");
		};
		for (const auto& texture : model.Textures)
		{
			texture.Validate();
			if (texture.Image >= model.Images.size())
				throw std::invalid_argument("Preview texture references an unknown image");
			nvrhi::SamplerDesc sampler;
			sampler.setMinFilter(texture.MinFilter == 9729 || texture.MinFilter == 9985 || texture.MinFilter == 9987)
				.setMagFilter(texture.MagFilter == 9729)
				.setMipFilter(texture.MinFilter == 9986 || texture.MinFilter == 9987)
				.setAddressU(address(texture.WrapS))
				.setAddressV(address(texture.WrapT));
			m_Samplers.push_back(device->createSampler(sampler));
		}
		for (const auto& sampler : m_Samplers)
			if (!sampler)
				throw std::runtime_error("Preview sampler creation failed");
		auto& meshOffsets = m_MeshOffsets;
		size_t vertexBudget = 0, indexBudget = 0;
		for (const auto& mesh : model.Meshes)
		{
			meshOffsets.push_back(m_Primitives.size());
			for (const auto& source : mesh.Primitives)
			{
				if (source.Vertices.empty() || source.Indices.empty() || source.Indices.size() % 3 ||
					source.Vertices.size() > 1000000 - vertexBudget || source.Indices.size() > 3000000 - indexBudget)
					throw std::invalid_argument("Invalid or oversized mesh preview geometry");
				vertexBudget += source.Vertices.size();
				indexBudget += source.Indices.size();
				for (auto index : source.Indices)
					if (index >= source.Vertices.size())
						throw std::invalid_argument("Mesh preview index is out of range");
				Primitive primitive;
				primitive.Minimum = glm::vec3(std::numeric_limits<float>::max());
				primitive.Maximum = glm::vec3(std::numeric_limits<float>::lowest());
				for (const auto& vertex : source.Vertices)
				{
					for (int channel = 0; channel < 3; ++channel)
						if (!std::isfinite(vertex.Position[channel]) || !std::isfinite(vertex.Normal[channel]))
							throw std::invalid_argument("Mesh preview positions and normals must be finite");
					for (const auto& uv : vertex.TexCoords)
						if (!std::isfinite(uv.x) || !std::isfinite(uv.y))
							throw std::invalid_argument("Mesh preview UVs must be finite");
					for (int channel = 0; channel < 4; ++channel)
						if (!std::isfinite(vertex.Color[channel]) || !std::isfinite(vertex.Tangent[channel]))
							throw std::invalid_argument("Mesh preview colors and tangents must be finite");
					primitive.Minimum = glm::min(primitive.Minimum, vertex.Position);
					primitive.Maximum = glm::max(primitive.Maximum, vertex.Position);
				}
				primitive.IndexCount = static_cast<uint32_t>(source.Indices.size());
				if (source.Material)
				{
					if (*source.Material >= model.Materials.size())
						throw std::invalid_argument("Invalid mesh preview material reference");
					primitive.Material = model.Materials[*source.Material];
				}
				for (int channel = 0; channel < 4; ++channel)
					if (!std::isfinite(primitive.Material.BaseColor[channel]))
						throw std::invalid_argument("Mesh preview material color must be finite");
				primitive.Material.Validate();
				const auto& material = primitive.Material;
				if (material.NormalTexture && !material.Unlit && !source.HasTangents)
					throw std::invalid_argument("Normal-mapped preview geometry requires tangents");
				MaterialConstants constants;
				constants.BaseColor = material.BaseColor;
				constants.Material = {material.Metallic, material.Roughness, material.Unlit ? 1.0f : 0.0f,
									  material.NormalTexture ? 1.0f : 0.0f};
				constants.EmissiveNormalScale = {material.Emissive,
												 material.NormalTexture ? material.NormalTexture->Scale : 1.0f};
				constants.AlphaOcclusion = {material.AlphaCutoff, static_cast<float>(material.AlphaMode),
											material.DoubleSided ? 1.0f : 0.0f,
											material.OcclusionTexture ? material.OcclusionTexture->Scale : 1.0f};
				primitive.Constants =
					device->createBuffer(nvrhi::BufferDesc()
											 .setByteSize(sizeof(constants))
											 .setIsConstantBuffer(true)
											 .setDebugName("Aster material constants")
											 .enableAutomaticStateTracking(nvrhi::ResourceStates::ConstantBuffer));
				if (!primitive.Constants)
					throw std::runtime_error("Material constant buffer creation failed");
				nvrhi::BindingSetDesc bindings;
				bindings.addItem(nvrhi::BindingSetItem::PushConstants(2, sizeof(DrawConstants)))
					.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_FrameConstants))
					.addItem(nvrhi::BindingSetItem::ConstantBuffer(1, primitive.Constants));
				auto shadowBindings = bindings;
				const std::array maps{&material.BaseColorTexture, &material.MetallicRoughnessTexture,
									  &material.NormalTexture, &material.OcclusionTexture, &material.EmissiveTexture};
				for (size_t map = 0; map < maps.size(); ++map)
				{
					size_t imageIndex = 0, samplerIndex = 0;
					auto subresources = nvrhi::AllSubresources;
					constants.UVTransform[map] = {0, 0, 1, 1};
					if (*maps[map])
					{
						const auto& view = **maps[map];
						if (view.Texture >= model.Textures.size())
							throw std::invalid_argument("Invalid preview material texture");
						const auto& texture = model.Textures[view.Texture];
						auto colorSpace = map == 0 || map == 4 ? ImageColorSpace::SRGB : ImageColorSpace::Linear;
						auto key = std::make_pair(texture.Image, colorSpace);
						auto found = imageCache.find(key);
						if (found == imageCache.end())
							found = imageCache.emplace(key, uploadImage(model.Images[texture.Image].Pixels, colorSpace))
										.first;
						imageIndex = found->second;
						samplerIndex = view.Texture + 1;
						if (texture.MinFilter == 9728 || texture.MinFilter == 9729)
							subresources.numMipLevels = 1;
						constants.UVTransform[map] = {view.Offset.x, view.Offset.y, view.UVScale.x, view.UVScale.y};
						constants.UVExtra[map] = {view.Rotation, static_cast<float>(view.TexCoord), 0, 0};
					}
					bindings.addItem(nvrhi::BindingSetItem::Texture_SRV(
						static_cast<uint32_t>(map), m_Textures[imageIndex], nvrhi::Format::UNKNOWN, subresources));
					bindings.addItem(
						nvrhi::BindingSetItem::Sampler(static_cast<uint32_t>(map), m_Samplers[samplerIndex]));
					if (map == 0)
						shadowBindings
							.addItem(nvrhi::BindingSetItem::Texture_SRV(0, m_Textures[imageIndex],
																		nvrhi::Format::UNKNOWN, subresources))
							.addItem(nvrhi::BindingSetItem::Sampler(0, m_Samplers[samplerIndex]));
				}
				commands->writeBuffer(primitive.Constants, &constants, sizeof(constants));
				bindings.addItem(nvrhi::BindingSetItem::Texture_SRV(5, m_Specular))
					.addItem(nvrhi::BindingSetItem::Texture_SRV(7, m_Shadows))
					.addItem(nvrhi::BindingSetItem::Texture_SRV(8, m_AmbientTexture))
					.addItem(nvrhi::BindingSetItem::Texture_SRV(6, m_BRDF))
					.addItem(nvrhi::BindingSetItem::Sampler(5, m_Samplers[0]));
				primitive.Bindings = device->createBindingSet(bindings, m_BindingLayout);
				primitive.ShadowBindings = device->createBindingSet(shadowBindings, m_ShadowLayout);
				if (!primitive.Bindings || !primitive.ShadowBindings)
					throw std::runtime_error("Preview material binding creation failed");
				nvrhi::BufferDesc vertexDesc;
				vertexDesc.setByteSize(source.Vertices.size() * sizeof(MeshVertex))
					.setIsVertexBuffer(true)
					.setDebugName("Aster mesh vertices")
					.enableAutomaticStateTracking(nvrhi::ResourceStates::VertexBuffer);
				nvrhi::BufferDesc indexDesc;
				indexDesc.setByteSize(source.Indices.size() * sizeof(uint32_t))
					.setIsIndexBuffer(true)
					.setDebugName("Aster mesh indices")
					.enableAutomaticStateTracking(nvrhi::ResourceStates::IndexBuffer);
				primitive.Vertices = device->createBuffer(vertexDesc);
				primitive.Indices = device->createBuffer(indexDesc);
				if (!primitive.Vertices || !primitive.Indices)
					throw std::runtime_error("GPU mesh allocation failed");
				commands->writeBuffer(primitive.Vertices, source.Vertices.data(),
									  source.Vertices.size() * sizeof(MeshVertex));
				commands->writeBuffer(primitive.Indices, source.Indices.data(),
									  source.Indices.size() * sizeof(uint32_t));
				m_Primitives.push_back(std::move(primitive));
			}
		}
		meshOffsets.push_back(m_Primitives.size());
		glm::vec3 minimum(std::numeric_limits<float>::max()), maximum(std::numeric_limits<float>::lowest());
		auto addMesh = [&](size_t meshIndex, const glm::mat4& world)
		{
			if (meshIndex >= model.Meshes.size())
				throw std::invalid_argument("Mesh preview node references an unknown mesh");
			for (int column = 0; column < 4; ++column)
				for (int row = 0; row < 4; ++row)
					if (!std::isfinite(world[column][row]))
						throw std::invalid_argument("Mesh preview transform must be finite");
			const auto& mesh = model.Meshes[meshIndex];
			for (size_t primitive = 0; primitive < mesh.Primitives.size(); ++primitive)
			{
				if (m_Instances.size() >= 100000)
					throw std::invalid_argument("Mesh preview instance budget exceeded");
				m_Instances.push_back({meshOffsets[meshIndex] + primitive, world});
				const auto& bounds = m_Primitives[meshOffsets[meshIndex] + primitive];
				for (int corner = 0; corner < 8; ++corner)
				{
					glm::vec3 position{corner & 1 ? bounds.Maximum.x : bounds.Minimum.x,
									   corner & 2 ? bounds.Maximum.y : bounds.Minimum.y,
									   corner & 4 ? bounds.Maximum.z : bounds.Minimum.z};
					auto point = world * glm::vec4(position, 1);
					for (int channel = 0; channel < 3; ++channel)
						if (!std::isfinite(point[channel]))
							throw std::invalid_argument("Mesh preview position must be finite");
					minimum = glm::min(minimum, glm::vec3(point));
					maximum = glm::max(maximum, glm::vec3(point));
				}
			}
		};
		if (!useAssetHierarchy || model.Nodes.empty())
			for (size_t mesh = 0; mesh < model.Meshes.size(); ++mesh)
				addMesh(mesh, glm::mat4(1));
		else
		{
			std::vector<bool> active(model.Nodes.size(), false);
			for (auto root : model.SceneRoots)
			{
				if (root >= model.Nodes.size())
					throw std::invalid_argument("Invalid mesh preview scene root");
				active[root] = true;
			}
			for (size_t index = 0; index < model.Nodes.size(); ++index)
			{
				auto ancestor = model.Nodes[index].Parent;
				size_t depth = 0;
				while (ancestor)
				{
					if (*ancestor >= model.Nodes.size() || ++depth > 256)
						throw std::invalid_argument("Invalid preview hierarchy");
					if (active[*ancestor])
					{
						active[index] = true;
						break;
					}
					ancestor = model.Nodes[*ancestor].Parent;
				}
				if (active[index] && model.Nodes[index].Mesh)
					addMesh(*model.Nodes[index].Mesh, model.Nodes[index].WorldTransform);
			}
		}
		if (m_Instances.empty())
			throw std::invalid_argument("Model contains no visible triangle primitives");
		m_Center = minimum * 0.5f + maximum * 0.5f;
		m_Radius = std::max(glm::length(maximum - m_Center), 0.1f);
		if (!std::isfinite(m_Radius))
			throw std::invalid_argument("Model bounds exceed preview range");
		recording.Close();
		recording.Submit();
		if (!device->waitForIdle())
			throw std::runtime_error("Mesh upload did not complete");
	}

	void MeshPreview::SetAmbientOcclusion(nvrhi::ITexture* occlusion)
	{
		if (occlusion)
		{
			const auto& desc = occlusion->getDesc();
			if (desc.dimension != nvrhi::TextureDimension::Texture2D || desc.format != nvrhi::Format::R8_UNORM ||
				desc.sampleCount != 1 || !desc.isShaderResource)
				throw std::invalid_argument("Ambient occlusion requires a sampled R8 image");
		}
		nvrhi::TextureHandle texture = occlusion ? nvrhi::TextureHandle(occlusion) : m_Textures[0];
		if (texture != m_AmbientTexture)
		{
			std::vector<nvrhi::BindingSetHandle> replacements;
			for (const auto& primitive : m_Primitives)
			{
				auto desc = *primitive.Bindings->getDesc();
				for (auto& binding : desc.bindings)
					if (binding.type == nvrhi::ResourceType::Texture_SRV && binding.slot == 8)
						binding = nvrhi::BindingSetItem::Texture_SRV(8, texture);
				auto replacement = m_Device->createBindingSet(desc, m_BindingLayout);
				if (!replacement)
					throw std::runtime_error("Ambient material binding creation failed");
				replacements.push_back(std::move(replacement));
			}
			for (size_t index = 0; index < m_Primitives.size(); ++index)
				m_Primitives[index].Bindings = std::move(replacements[index]);
		}
		m_AmbientTexture = std::move(texture);
		m_AmbientEnabled = occlusion != nullptr;
	}

	void MeshPreview::SetShadows(nvrhi::ITexture* shadows, std::span<const glm::mat4> matrices)
	{
		if (matrices.size() > MaxDirectionalLights || (!shadows && !matrices.empty()))
			throw std::invalid_argument("Invalid shadow texture or camera count");
		if (shadows)
		{
			const auto& desc = shadows->getDesc();
			if (desc.dimension != nvrhi::TextureDimension::Texture2DArray || desc.format != nvrhi::Format::D32 ||
				desc.arraySize < matrices.size() || desc.sampleCount != 1 || !desc.isShaderResource)
				throw std::invalid_argument("Shadows require a sampled D32 array");
		}
		std::array<glm::mat4, MaxDirectionalLights> cameras{};
		for (size_t index = 0; index < matrices.size(); ++index)
		{
			for (int column = 0; column < 4; ++column)
				for (int row = 0; row < 4; ++row)
					if (!std::isfinite(matrices[index][column][row]))
						throw std::invalid_argument("Shadow camera must be finite");
			cameras[index] = matrices[index];
			double determinant = glm::determinant(glm::dmat4(matrices[index]));
			if (!std::isfinite(determinant) || determinant == 0)
				throw std::invalid_argument("Shadow camera must be invertible");
		}
		nvrhi::TextureHandle texture = shadows ? nvrhi::TextureHandle(shadows) : m_EmptyShadows;
		if (texture != m_Shadows)
		{
			std::vector<nvrhi::BindingSetHandle> replacements;
			for (const auto& primitive : m_Primitives)
			{
				auto desc = *primitive.Bindings->getDesc();
				for (auto& binding : desc.bindings)
					if (binding.type == nvrhi::ResourceType::Texture_SRV && binding.slot == 7)
						binding = nvrhi::BindingSetItem::Texture_SRV(7, texture);
				auto replacement = m_Device->createBindingSet(desc, m_BindingLayout);
				if (!replacement)
					throw std::runtime_error("Shadow material binding creation failed");
				replacements.push_back(std::move(replacement));
			}
			for (size_t index = 0; index < m_Primitives.size(); ++index)
				m_Primitives[index].Bindings = std::move(replacements[index]);
		}
		m_Shadows = std::move(texture);
		m_ShadowMatrices = cameras;
		m_ShadowCount = matrices.size();
	}

	void MeshPreview::SetDirectionalLights(std::span<const DirectionalLight> lights)
	{
		if (lights.size() > MaxDirectionalLights)
			throw std::invalid_argument("At most four directional lights are supported");
		std::array<glm::vec4, MaxDirectionalLights> directions{}, radiance{};
		for (size_t index = 0; index < lights.size(); ++index)
		{
			const auto& light = lights[index];
			for (int channel = 0; channel < 3; ++channel)
				if (!std::isfinite(light.DirectionToLight[channel]) || !std::isfinite(light.Radiance[channel]) ||
					light.Radiance[channel] < 0 || light.Radiance[channel] > 1000000)
					throw std::invalid_argument("Directional light direction/radiance is invalid");
			auto direction = glm::dvec3(light.DirectionToLight);
			double length = glm::length(direction);
			if (length == 0)
				throw std::invalid_argument("Directional light direction must be nonzero");
			directions[index] = glm::vec4(glm::vec3(direction / length), 0);
			radiance[index] = glm::vec4(light.Radiance, 0);
		}
		m_LightDirections = directions;
		m_LightRadiance = radiance;
		m_LightCount = lights.size();
	}

	void MeshPreview::SetEnvironment(const EnvironmentMap* environment, float intensity, float rotation,
									 const EnvironmentTextures* textures)
	{
		if (!std::isfinite(intensity) || intensity < 0 || intensity > 10000 || !std::isfinite(rotation) ||
			(textures && !environment))
			throw std::invalid_argument("Invalid preview environment intensity or rotation");
		std::array<glm::vec4, 9> diffuse{};
		if (environment)
			for (size_t index = 0; index < diffuse.size(); ++index)
			{
				auto coefficient = environment->GetDiffuseCoefficients()[index];
				for (int channel = 0; channel < 3; ++channel)
					if (!std::isfinite(coefficient[channel]) || std::abs(coefficient[channel]) > 1e30f)
						throw std::invalid_argument("Environment coefficients exceed GPU lighting range");
				diffuse[index] = {coefficient, 0};
			}
		double angle = std::remainder(static_cast<double>(rotation), 6.283185307179586);
		nvrhi::TextureHandle cube = textures ? nvrhi::TextureHandle(textures->GetSpecular()) : m_BlackEnvironment;
		nvrhi::TextureHandle brdf = textures ? nvrhi::TextureHandle(textures->GetBRDF()) : m_Textures[0];
		if (m_Specular != cube || m_BRDF != brdf)
		{
			std::vector<nvrhi::BindingSetHandle> replacements;
			replacements.reserve(m_Primitives.size());
			for (const auto& primitive : m_Primitives)
			{
				auto bindings = *primitive.Bindings->getDesc();
				for (auto& binding : bindings.bindings)
					if (binding.type == nvrhi::ResourceType::Texture_SRV)
					{
						if (binding.slot == 5)
							binding = nvrhi::BindingSetItem::Texture_SRV(5, cube);
						if (binding.slot == 6)
							binding = nvrhi::BindingSetItem::Texture_SRV(6, brdf);
					}
				auto replacement = m_Device->createBindingSet(bindings, m_BindingLayout);
				if (!replacement)
					throw std::runtime_error("Environment material binding creation failed");
				replacements.push_back(std::move(replacement));
			}
			for (size_t index = 0; index < m_Primitives.size(); ++index)
				m_Primitives[index].Bindings = std::move(replacements[index]);
			m_Specular = std::move(cube);
			m_BRDF = std::move(brdf);
		}
		m_SpecularInfo = {textures ? 1.0f : 0.0f, textures ? static_cast<float>(textures->GetMipLevels() - 1) : 0, 0,
						  0};
		m_Environment = {environment ? 1.0f : 0.0f, intensity, static_cast<float>(std::sin(angle)),
						 static_cast<float>(std::cos(angle))};
		m_Diffuse = diffuse;
	}

	glm::vec3 MeshPreview::GetPreviewCameraPosition(float aspect) const
	{
		if (!std::isfinite(aspect) || aspect <= 0)
			throw std::invalid_argument("Preview aspect must be positive and finite");
		float distance = m_Radius * 3.0f * std::max(1.0f, 1.0f / aspect);
		return m_Center + glm::vec3(0, 0, distance);
	}

	glm::mat4 MeshPreview::GetPreviewCamera(float aspect) const
	{
		CameraComponent camera;
		auto eye = GetPreviewCameraPosition(aspect);
		camera.NearClip = m_Radius * 0.01f;
		camera.FarClip = glm::length(eye - m_Center) + m_Radius * 4.0f;
		return camera.GetProjection(aspect) * glm::lookAtRH(eye, m_Center, glm::vec3(0, 1, 0));
	}

	void MeshPreview::Draw(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
						   const glm::mat4& viewProjection, glm::vec3 cameraPosition)
	{
		auto items = m_Instances;
		DescribeDrawItems(items, viewProjection);
		std::stable_sort(
			items.begin(), items.end(), [](const auto& left, const auto& right)
			{ return left.Blended != right.Blended ? !left.Blended : left.Blended && left.Depth > right.Depth; });
		DrawItems(commands, framebuffer, items, viewProjection, cameraPosition);
	}

	void MeshPreview::DrawMesh(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer, size_t meshIndex,
							   const glm::mat4& world, const glm::mat4& viewProjection, glm::vec3 cameraPosition)
	{
		const std::array meshes{MeshInstance{meshIndex, world}};
		DrawMeshes(commands, framebuffer, meshes, viewProjection, cameraPosition);
	}

	void MeshPreview::DrawMeshes(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
								 std::span<const MeshInstance> meshes, const glm::mat4& viewProjection,
								 glm::vec3 cameraPosition)
	{
		DrawMeshBatch(commands, framebuffer, meshes, viewProjection, cameraPosition, false);
	}

	void MeshPreview::DrawShadowMeshes(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
									   std::span<const MeshInstance> meshes, const glm::mat4& viewProjection)
	{
		DrawMeshBatch(commands, framebuffer, meshes, viewProjection, {}, true);
	}
	void MeshPreview::DrawDepthMeshes(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
									  std::span<const MeshInstance> meshes, const glm::mat4& viewProjection)
	{
		DrawMeshBatch(commands, framebuffer, meshes, viewProjection, {}, true, false);
	}

	void MeshPreview::DrawMeshBatch(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
									std::span<const MeshInstance> meshes, const glm::mat4& viewProjection,
									glm::vec3 cameraPosition, bool shadow, bool depthBias)
	{
		auto instances = CollectDrawItems(meshes, viewProjection);
		if (!shadow)
			std::stable_sort(
				instances.begin(), instances.end(), [](const auto& left, const auto& right)
				{ return left.Blended != right.Blended ? !left.Blended : left.Blended && left.Depth > right.Depth; });
		DrawInstances(commands, framebuffer, viewProjection, cameraPosition, instances, shadow, depthBias);
	}

	std::vector<MeshPreview::DrawItem> MeshPreview::CollectDrawItems(std::span<const MeshInstance> meshes,
																	 const glm::mat4& viewProjection) const
	{
		std::vector<DrawItem> instances;
		for (const auto& mesh : meshes)
		{
			if (mesh.MeshIndex >= m_MeshOffsets.size() - 1)
				throw std::out_of_range("Unknown scene mesh index");
			for (size_t index = m_MeshOffsets[mesh.MeshIndex]; index < m_MeshOffsets[mesh.MeshIndex + 1]; ++index)
			{
				if (instances.size() >= 100000)
					throw std::invalid_argument("Scene draw budget exceeded");
				instances.push_back({index, mesh.World});
			}
		}
		DescribeDrawItems(instances, viewProjection);
		return instances;
	}

	void MeshPreview::DescribeDrawItems(std::span<DrawItem> items, const glm::mat4& viewProjection) const
	{
		for (auto& item : items)
		{
			const auto& primitive = m_Primitives.at(item.PrimitiveIndex);
			item.Depth = GetPrimitiveDrawDepth(primitive.Minimum, primitive.Maximum, item.World, viewProjection);
			item.Blended = primitive.Material.AlphaMode == MaterialAlphaMode::Blend;
		}
	}

	void MeshPreview::DrawItems(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
								std::span<const DrawItem> items, const glm::mat4& viewProjection,
								glm::vec3 cameraPosition)
	{
		if (items.size() > 100000)
			throw std::invalid_argument("Scene draw budget exceeded");
		DrawInstances(commands, framebuffer, viewProjection, cameraPosition, items);
	}

	void MeshPreview::DrawInstances(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
									const glm::mat4& viewProjection, glm::vec3 cameraPosition,
									std::span<const Instance> instances, bool shadow, bool depthBias)
	{
		if (!commands || !framebuffer)
			throw std::invalid_argument("Mesh drawing requires commands and a framebuffer");
		if (shadow && (!framebuffer->getDesc().colorAttachments.empty() ||
					   framebuffer->getFramebufferInfo().depthFormat != nvrhi::Format::D32 ||
					   framebuffer->getFramebufferInfo().sampleCount != 1))
			throw std::invalid_argument("Shadow drawing requires a depth-only single-sample D32 target");
		auto format =
			shadow ? nvrhi::Format::UNKNOWN : framebuffer->getDesc().colorAttachments.at(0).texture->getDesc().format;
		if (!shadow && format != nvrhi::Format::RGBA16_FLOAT)
			throw std::invalid_argument("Scene mesh rendering requires an HDR RGBA16F target");
		auto depthFormat = framebuffer->getFramebufferInfo().depthFormat;
		FrameConstants frame;
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
				if (!std::isfinite(viewProjection[column][row]))
					throw std::invalid_argument("Preview view projection must be finite");
		for (int channel = 0; channel < 3; ++channel)
			if (!std::isfinite(cameraPosition[channel]))
				throw std::invalid_argument("Preview camera position must be finite");
		frame.ViewProjection = viewProjection;
		// Public camera matrices target a positive Vulkan viewport. NVRHI uses
		// a negative viewport height to emulate DirectX coordinates.
		for (int column = 0; column < 4; ++column)
			frame.ViewProjection[column][1] *= -1;
		frame.CameraPosition = glm::vec4(cameraPosition, 1);
		frame.LightDirections = m_LightDirections;
		frame.LightRadiance = m_LightRadiance;
		frame.LightCount.x = static_cast<float>(m_LightCount);
		frame.ShadowMatrices = m_ShadowMatrices;
		frame.ShadowInfo.x = static_cast<float>(m_ShadowCount);
		frame.ShadowInfo.y = m_AmbientEnabled ? 1.0f : 0.0f;
		frame.Environment = m_Environment;
		frame.Specular = m_SpecularInfo;
		frame.Diffuse = m_Diffuse;
		commands->writeBuffer(m_FrameConstants, &frame, sizeof(frame));
		const auto& info = framebuffer->getFramebufferInfo();
		for (const auto& instance : instances)
		{
			for (int column = 0; column < 4; ++column)
				for (int row = 0; row < 4; ++row)
					if (!std::isfinite(instance.World[column][row]))
						throw std::invalid_argument("Scene world transform must be finite");
			const auto& primitive = m_Primitives.at(instance.PrimitiveIndex);
			const auto& material = primitive.Material;
			const bool blended = material.AlphaMode == MaterialAlphaMode::Blend;
			if (shadow && blended)
				continue; // Transparent surfaces do not occlude shadow or SSAO depth.
			bool mirrored = glm::determinant(glm::mat3(instance.World)) < 0;
			auto& pipeline =
				m_Pipelines[{format, depthFormat, material.DoubleSided, mirrored, shadow && depthBias, blended}];
			if (!pipeline)
			{
				nvrhi::GraphicsPipelineDesc desc;
				desc.setVertexShader(m_VertexShader)
					.setPixelShader(shadow ? m_ShadowFragmentShader : m_FragmentShader)
					.setInputLayout(m_InputLayout)
					.addBindingLayout(shadow ? m_ShadowLayout : m_BindingLayout);
				desc.renderState.rasterState
					.setCullMode(material.DoubleSided ? nvrhi::RasterCullMode::None : nvrhi::RasterCullMode::Back)
					.setFrontCounterClockwise(!mirrored)
					.enableDepthClip();
				if (shadow && depthBias)
					desc.renderState.rasterState.setDepthBias(1).setSlopeScaleDepthBias(1.5f);
				desc.renderState.depthStencilState.setDepthTestEnable(depthFormat != nvrhi::Format::UNKNOWN)
					.setDepthWriteEnable(depthFormat != nvrhi::Format::UNKNOWN && !blended);
				if (blended)
					desc.renderState.blendState.targets[0]
						.setBlendEnable(true)
						.setSrcBlend(nvrhi::BlendFactor::SrcAlpha)
						.setDestBlend(nvrhi::BlendFactor::InvSrcAlpha)
						.setSrcBlendAlpha(nvrhi::BlendFactor::One)
						.setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha);
				pipeline = m_Device->createGraphicsPipeline(desc, framebuffer->getFramebufferInfo());
				if (!pipeline)
					throw std::runtime_error("Mesh preview graphics pipeline creation failed");
			}
			nvrhi::GraphicsState state;
			state.setPipeline(pipeline)
				.setFramebuffer(framebuffer)
				.addBindingSet(shadow ? primitive.ShadowBindings : primitive.Bindings)
				.setViewport(nvrhi::ViewportState().addViewportAndScissorRect(
					nvrhi::Viewport(static_cast<float>(info.width), static_cast<float>(info.height))))
				.addVertexBuffer(nvrhi::VertexBufferBinding{primitive.Vertices, 0, 0})
				.setIndexBuffer(nvrhi::IndexBufferBinding{primitive.Indices, nvrhi::Format::R32_UINT, 0});
			commands->setGraphicsState(state);
			DrawConstants constants;
			constants.Model = instance.World;
			commands->setPushConstants(&constants, sizeof(constants));
			commands->drawIndexed(nvrhi::DrawArguments().setVertexCount(primitive.IndexCount));
		}
	}

}
