#include "Aster/Renderer/MeshPreview.h"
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
			glm::mat4 ViewProjectionModel{1};
			glm::vec4 BaseColor{1};
		};
		static_assert(sizeof(DrawConstants) == 80);
		static_assert(std::is_standard_layout_v<MeshVertex>);
	}

	MeshPreview::MeshPreview(nvrhi::IDevice* device, const ModelAsset& model) : m_Device(device)
	{
		if (!device)
			throw std::invalid_argument("Mesh preview requires a device");
		m_VertexShader = device->createShader(
			nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Vertex).setDebugName("Aster mesh vertex"),
			AsterMeshVertexShader, sizeof(AsterMeshVertexShader));
		m_FragmentShader = device->createShader(
			nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Pixel).setDebugName("Aster mesh fragment"),
			AsterMeshFragmentShader, sizeof(AsterMeshFragmentShader));
		nvrhi::VertexAttributeDesc attributes[] = {nvrhi::VertexAttributeDesc()
													   .setName("POSITION")
													   .setFormat(nvrhi::Format::RGB32_FLOAT)
													   .setOffset(static_cast<uint32_t>(offsetof(MeshVertex, Position)))
													   .setElementStride(sizeof(MeshVertex)),
												   nvrhi::VertexAttributeDesc()
													   .setName("COLOR")
													   .setFormat(nvrhi::Format::RGBA32_FLOAT)
													   .setOffset(static_cast<uint32_t>(offsetof(MeshVertex, Color)))
													   .setElementStride(sizeof(MeshVertex))};
		m_InputLayout = device->createInputLayout(attributes, 2);
		m_BindingLayout = device->createBindingLayout(
			nvrhi::BindingLayoutDesc()
				.setVisibility(nvrhi::ShaderType::Vertex)
				.addItem(nvrhi::BindingLayoutItem::PushConstants(0, sizeof(DrawConstants))));
		if (!m_VertexShader || !m_FragmentShader || !m_InputLayout || !m_BindingLayout)
			throw std::runtime_error("Mesh preview shader/layout creation failed");
		m_BindingSet = device->createBindingSet(
			nvrhi::BindingSetDesc().addItem(nvrhi::BindingSetItem::PushConstants(0, sizeof(DrawConstants))),
			m_BindingLayout);
		if (!m_BindingSet)
			throw std::runtime_error("Mesh preview binding creation failed");
		auto commands = device->createCommandList();
		if (!commands)
			throw std::runtime_error("Mesh upload command list creation failed");
		commands->open();
		std::vector<size_t> meshOffsets;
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
						if (!std::isfinite(vertex.Position[channel]))
							throw std::invalid_argument("Mesh preview positions must be finite");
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
					primitive.Color = model.Materials[*source.Material].BaseColor;
				}
				for (int channel = 0; channel < 4; ++channel)
					if (!std::isfinite(primitive.Color[channel]))
						throw std::invalid_argument("Mesh preview material color must be finite");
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
		if (model.Nodes.empty())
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
		commands->close();
		device->executeCommandList(commands);
		if (!device->waitForIdle())
			throw std::runtime_error("Mesh upload did not complete");
	}

	glm::mat4 MeshPreview::GetPreviewCamera(float aspect) const
	{
		CameraComponent camera;
		float distance = m_Radius * 3.0f * std::max(1.0f, 1.0f / aspect);
		camera.NearClip = m_Radius * 0.01f;
		camera.FarClip = distance + m_Radius * 4.0f;
		return camera.GetProjection(aspect) *
			   glm::lookAtRH(m_Center + glm::vec3(0, 0, distance), m_Center, glm::vec3(0, 1, 0));
	}

	void MeshPreview::Draw(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
						   const glm::mat4& viewProjection)
	{
		auto format = framebuffer->getDesc().colorAttachments.at(0).texture->getDesc().format;
		auto depthFormat = framebuffer->getFramebufferInfo().depthFormat;
		auto& pipeline = m_Pipelines[{format, depthFormat}];
		if (!pipeline)
		{
			nvrhi::GraphicsPipelineDesc desc;
			desc.setVertexShader(m_VertexShader)
				.setPixelShader(m_FragmentShader)
				.setInputLayout(m_InputLayout)
				.addBindingLayout(m_BindingLayout);
			desc.renderState.rasterState.setCullNone().enableDepthClip();
			desc.renderState.depthStencilState.setDepthTestEnable(depthFormat != nvrhi::Format::UNKNOWN)
				.setDepthWriteEnable(depthFormat != nvrhi::Format::UNKNOWN);
			pipeline = m_Device->createGraphicsPipeline(desc, framebuffer->getFramebufferInfo());
			if (!pipeline)
				throw std::runtime_error("Mesh preview graphics pipeline creation failed");
		}
		const auto& info = framebuffer->getFramebufferInfo();
		for (const auto& instance : m_Instances)
		{
			const auto& primitive = m_Primitives[instance.PrimitiveIndex];
			nvrhi::GraphicsState state;
			state.setPipeline(pipeline)
				.setFramebuffer(framebuffer)
				.addBindingSet(m_BindingSet)
				.setViewport(nvrhi::ViewportState().addViewportAndScissorRect(
					nvrhi::Viewport(static_cast<float>(info.width), static_cast<float>(info.height))))
				.addVertexBuffer(nvrhi::VertexBufferBinding{primitive.Vertices, 0, 0})
				.setIndexBuffer(nvrhi::IndexBufferBinding{primitive.Indices, nvrhi::Format::R32_UINT, 0});
			commands->setGraphicsState(state);
			DrawConstants constants{viewProjection * instance.World, primitive.Color};
			commands->setPushConstants(&constants, sizeof(constants));
			commands->drawIndexed(nvrhi::DrawArguments().setVertexCount(primitive.IndexCount));
		}
	}

}
