#pragma once

#include "Aster/Assets/ModelAsset.h"

#include <nvrhi/nvrhi.h>

#include <map>
#include <tuple>

namespace Aster
{

	// Internal asset preview pass. The owning Vulkan context outlives all resources.
	class MeshPreview
	{
	public:
		MeshPreview(nvrhi::IDevice* device, const ModelAsset& model);
		void Draw(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer, const glm::mat4& viewProjection,
				  glm::vec3 cameraPosition = {0, 0, 5});
		glm::mat4 GetPreviewCamera(float aspect) const;
		glm::vec3 GetPreviewCameraPosition(float aspect) const;

	private:
		struct Primitive
		{
			nvrhi::BufferHandle Vertices, Indices;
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
		nvrhi::DeviceHandle m_Device;
		nvrhi::ShaderHandle m_VertexShader, m_FragmentShader;
		nvrhi::InputLayoutHandle m_InputLayout;
		nvrhi::BindingLayoutHandle m_BindingLayout;
		nvrhi::BufferHandle m_FrameConstants;
		std::vector<nvrhi::TextureHandle> m_Textures;
		std::vector<nvrhi::SamplerHandle> m_Samplers;
		std::map<std::tuple<nvrhi::Format, nvrhi::Format, bool, bool>, nvrhi::GraphicsPipelineHandle> m_Pipelines;
		std::vector<Primitive> m_Primitives;
		std::vector<Instance> m_Instances;
		glm::vec3 m_Center{0};
		float m_Radius = 1;
	};

}
