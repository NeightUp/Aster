#include "Aster/Renderer/MeshPreview.h"
#include "Aster/Assets/ImageMipChain.h"
#include "Aster/Renderer/CommandRecording.h"
#include "Aster/Scene/CameraComponent.h"

#include <AsterMeshFragmentShader.h>
#include <AsterMeshVertexShader.h>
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
			glm::vec4 BaseColor{1};
			glm::vec4 Material{0, 1, 0, 0};
			glm::vec4 UVTransform{0, 0, 1, 1};
			glm::vec4 Extra{0};
		};
		struct FrameConstants
		{
			glm::mat4 ViewProjection{1};
			glm::vec4 CameraPosition{0, 0, 5, 1};
			glm::vec4 LightDirection{0.35f, 0.75f, 1.0f, 0};
			glm::vec4 LightColor{3, 3, 3, 0};
		};
		static_assert(sizeof(DrawConstants) == 128);
		static_assert(sizeof(FrameConstants) == 112);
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
			attribute("TEXCOORD1", nvrhi::Format::RG32_FLOAT, offsetof(MeshVertex, TexCoords) + sizeof(glm::vec2))};
		m_InputLayout = device->createInputLayout(attributes.data(), static_cast<uint32_t>(attributes.size()));
		m_BindingLayout =
			device->createBindingLayout(nvrhi::BindingLayoutDesc()
											.setVisibility(nvrhi::ShaderType::AllGraphics)
											.setBindingOffsets(nvrhi::VulkanBindingOffsets()
																   .setConstantBufferOffset(0)
																   .setShaderResourceOffset(1)
																   .setSamplerOffset(2))
											.addItem(nvrhi::BindingLayoutItem::PushConstants(1, sizeof(DrawConstants)))
											.addItem(nvrhi::BindingLayoutItem::VolatileConstantBuffer(0))
											.addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
											.addItem(nvrhi::BindingLayoutItem::Sampler(0)));
		if (!m_VertexShader || !m_FragmentShader || !m_InputLayout || !m_BindingLayout)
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
		auto uploadImage = [&](const ImagePixels& pixels)
		{
			uint64_t bytes = static_cast<uint64_t>(pixels.Width) * pixels.Height * 4;
			if (!pixels.Width || !pixels.Height || pixels.Width > 16384 || pixels.Height > 16384 ||
				bytes != pixels.RGBA.size() || bytes > 256 * 1024 * 1024 - textureBytes)
				throw std::invalid_argument("Invalid or oversized preview image");
			textureBytes += static_cast<size_t>(bytes);
			auto levels = BuildImageMipChain(pixels, ImageColorSpace::SRGB);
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
				.setFormat(nvrhi::Format::SRGBA8_UNORM)
				.setDebugName("Aster base-color image")
				.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
			auto image = device->createTexture(desc);
			if (!image)
				throw std::runtime_error("GPU preview texture allocation failed");
			for (size_t level = 0; level < levels.size(); ++level)
				commands->writeTexture(image, 0, static_cast<uint32_t>(level), levels[level].RGBA.data(),
									   static_cast<size_t>(levels[level].Width) * 4);
			m_Textures.push_back(std::move(image));
		};
		uploadImage(ImagePixels{1, 1, {255, 255, 255, 255}});
		for (const auto& image : model.Images)
			uploadImage(image.Pixels);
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
						if (!std::isfinite(vertex.Color[channel]))
							throw std::invalid_argument("Mesh preview vertex colors must be finite");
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
				if (primitive.Material.AlphaMode == MaterialAlphaMode::Blend)
					throw std::invalid_argument("Blended transparency is not supported in the preview pass yet");
				size_t imageIndex = 0, samplerIndex = 0;
				auto subresources = nvrhi::AllSubresources;
				if (primitive.Material.BaseColorTexture)
				{
					auto textureIndex = primitive.Material.BaseColorTexture->Texture;
					if (textureIndex >= model.Textures.size())
						throw std::invalid_argument("Invalid preview material texture");
					imageIndex = model.Textures[textureIndex].Image + 1;
					samplerIndex = textureIndex + 1;
					if (model.Textures[textureIndex].MinFilter == 9728 ||
						model.Textures[textureIndex].MinFilter == 9729)
						subresources.numMipLevels = 1;
				}
				primitive.Bindings = device->createBindingSet(
					nvrhi::BindingSetDesc()
						.addItem(nvrhi::BindingSetItem::PushConstants(1, sizeof(DrawConstants)))
						.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_FrameConstants))
						.addItem(nvrhi::BindingSetItem::Texture_SRV(0, m_Textures[imageIndex], nvrhi::Format::UNKNOWN,
																	subresources))
						.addItem(nvrhi::BindingSetItem::Sampler(0, m_Samplers[samplerIndex])),
					m_BindingLayout);
				if (!primitive.Bindings)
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
		DrawInstances(commands, framebuffer, viewProjection, cameraPosition, m_Instances);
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
		std::vector<Instance> instances;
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
		DrawInstances(commands, framebuffer, viewProjection, cameraPosition, instances);
	}

	void MeshPreview::DrawInstances(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
									const glm::mat4& viewProjection, glm::vec3 cameraPosition,
									std::span<const Instance> instances)
	{
		auto format = framebuffer->getDesc().colorAttachments.at(0).texture->getDesc().format;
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
		commands->writeBuffer(m_FrameConstants, &frame, sizeof(frame));
		const auto& info = framebuffer->getFramebufferInfo();
		for (const auto& instance : instances)
		{
			for (int column = 0; column < 4; ++column)
				for (int row = 0; row < 4; ++row)
					if (!std::isfinite(instance.World[column][row]))
						throw std::invalid_argument("Scene world transform must be finite");
			const auto& primitive = m_Primitives[instance.PrimitiveIndex];
			const auto& material = primitive.Material;
			bool mirrored = glm::determinant(glm::mat3(instance.World)) < 0;
			auto& pipeline = m_Pipelines[{format, depthFormat, material.DoubleSided, mirrored}];
			if (!pipeline)
			{
				nvrhi::GraphicsPipelineDesc desc;
				desc.setVertexShader(m_VertexShader)
					.setPixelShader(m_FragmentShader)
					.setInputLayout(m_InputLayout)
					.addBindingLayout(m_BindingLayout);
				desc.renderState.rasterState
					.setCullMode(material.DoubleSided ? nvrhi::RasterCullMode::None : nvrhi::RasterCullMode::Back)
					.setFrontCounterClockwise(!mirrored)
					.enableDepthClip();
				desc.renderState.depthStencilState.setDepthTestEnable(depthFormat != nvrhi::Format::UNKNOWN)
					.setDepthWriteEnable(depthFormat != nvrhi::Format::UNKNOWN);
				pipeline = m_Device->createGraphicsPipeline(desc, framebuffer->getFramebufferInfo());
				if (!pipeline)
					throw std::runtime_error("Mesh preview graphics pipeline creation failed");
			}
			nvrhi::GraphicsState state;
			state.setPipeline(pipeline)
				.setFramebuffer(framebuffer)
				.addBindingSet(primitive.Bindings)
				.setViewport(nvrhi::ViewportState().addViewportAndScissorRect(
					nvrhi::Viewport(static_cast<float>(info.width), static_cast<float>(info.height))))
				.addVertexBuffer(nvrhi::VertexBufferBinding{primitive.Vertices, 0, 0})
				.setIndexBuffer(nvrhi::IndexBufferBinding{primitive.Indices, nvrhi::Format::R32_UINT, 0});
			commands->setGraphicsState(state);
			DrawConstants constants;
			constants.Model = instance.World;
			constants.BaseColor = material.BaseColor;
			constants.Material = {material.Metallic, material.Roughness, material.Unlit ? 1.0f : 0.0f, 0};
			constants.Extra = {0, material.AlphaCutoff, material.AlphaMode == MaterialAlphaMode::Mask ? 1.0f : 0.0f,
							   material.DoubleSided ? 1.0f : 0.0f};
			if (material.BaseColorTexture)
			{
				const auto& texture = *material.BaseColorTexture;
				constants.Material.w = static_cast<float>(texture.TexCoord);
				constants.UVTransform = {texture.Offset.x, texture.Offset.y, texture.UVScale.x, texture.UVScale.y};
				constants.Extra.x = texture.Rotation;
			}
			commands->setPushConstants(&constants, sizeof(constants));
			commands->drawIndexed(nvrhi::DrawArguments().setVertexCount(primitive.IndexCount));
		}
	}

}
