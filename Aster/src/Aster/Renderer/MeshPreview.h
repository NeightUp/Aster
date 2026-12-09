#pragma once

#include "Aster/Assets/EnvironmentMap.h"
#include "Aster/Assets/ModelAsset.h"

#include <nvrhi/nvrhi.h>

#include <map>
#include <span>
#include <tuple>

namespace Aster
{

	// Linear HDR material pass for asset previews and explicit scene mesh instances.
	// Draw targets RGBA16F; apply ToneMapper once after all scene meshes.
	// The owning Vulkan context outlives all resources.
	class MeshPreview
	{
	public:
		struct MeshInstance
		{
			size_t MeshIndex = 0;
			glm::mat4 World{1};
		};
		MeshPreview(nvrhi::IDevice* device, const ModelAsset& model, bool useAssetHierarchy = true);
		// Copies diffuse lighting coefficients; source lifetime need not span Draw.
		void SetEnvironment(const EnvironmentMap* environment, float intensity = 1, float rotation = 0);
		void Draw(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer, const glm::mat4& viewProjection,
				  glm::vec3 cameraPosition = {0, 0, 5});
		void DrawMesh(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer, size_t meshIndex,
					  const glm::mat4& world, const glm::mat4& viewProjection, glm::vec3 cameraPosition);
		void DrawMeshes(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
						std::span<const MeshInstance> meshes, const glm::mat4& viewProjection,
						glm::vec3 cameraPosition);
		glm::mat4 GetPreviewCamera(float aspect) const;
		glm::vec3 GetPreviewCameraPosition(float aspect) const;

	private:
		struct Primitive
		{
			nvrhi::BufferHandle Vertices, Indices, Constants;
			uint32_t IndexCount = 0;
			MaterialAsset Material;
			nvrhi::BindingSetHandle Bindings;
			glm::vec3 Minimum{0}, Maximum{0};
		};
		struct Instance
		{
			size_t PrimitiveIndex = 0;
			glm::mat4 World{1};
		};
		void DrawInstances(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer,
						   const glm::mat4& viewProjection, glm::vec3 cameraPosition,
						   std::span<const Instance> instances);
		nvrhi::DeviceHandle m_Device;
		nvrhi::ShaderHandle m_VertexShader, m_FragmentShader;
		nvrhi::InputLayoutHandle m_InputLayout;
		nvrhi::BindingLayoutHandle m_BindingLayout;
		nvrhi::BufferHandle m_FrameConstants;
		glm::vec4 m_Environment{0, 1, 0, 1};
		std::array<glm::vec4, 9> m_Diffuse{};
		std::vector<nvrhi::TextureHandle> m_Textures;
		std::vector<nvrhi::SamplerHandle> m_Samplers;
		std::map<std::tuple<nvrhi::Format, nvrhi::Format, bool, bool>, nvrhi::GraphicsPipelineHandle> m_Pipelines;
		std::vector<Primitive> m_Primitives;
		std::vector<size_t> m_MeshOffsets;
		std::vector<Instance> m_Instances;
		glm::vec3 m_Center{0};
		float m_Radius = 1;
	};

}
