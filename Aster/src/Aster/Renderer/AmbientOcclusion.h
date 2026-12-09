#pragma once
#include <glm/glm.hpp>
#include <nvrhi/nvrhi.h>

namespace Aster
{
	// Serialized-frame depth reconstruction, hemisphere SSAO and bilateral filter.
	// The caller fills GetDepthFramebuffer() with unbiased camera depth first.
	// Device/context outlive this object and all recorded work.
	class AmbientOcclusion
	{
	public:
		explicit AmbientOcclusion(nvrhi::IDevice* device);
		AmbientOcclusion(const AmbientOcclusion&) = delete;
		AmbientOcclusion& operator=(const AmbientOcclusion&) = delete;
		void Resize(uint32_t width, uint32_t height);
		void Draw(nvrhi::ICommandList* commands, const glm::mat4& viewProjection, glm::vec3 eye, float radius = 0.5f,
				  float bias = 0.02f, float strength = 1);
		nvrhi::IFramebuffer* GetDepthFramebuffer() const
		{
			return m_DepthFramebuffer;
		}
		nvrhi::ITexture* GetDepth() const
		{
			return m_Depth;
		}
		nvrhi::ITexture* GetTexture() const
		{
			return m_Filtered;
		}

	private:
		nvrhi::DeviceHandle m_Device;
		nvrhi::ShaderHandle m_Vertex, m_OcclusionShader, m_FilterShader;
		nvrhi::BindingLayoutHandle m_Layout;
		nvrhi::SamplerHandle m_Sampler;
		nvrhi::BufferHandle m_Constants;
		nvrhi::TextureHandle m_Depth, m_Raw, m_Filtered;
		nvrhi::FramebufferHandle m_DepthFramebuffer, m_RawFramebuffer, m_FilteredFramebuffer;
		nvrhi::GraphicsPipelineHandle m_OcclusionPipeline, m_FilterPipeline;
		nvrhi::BindingSetHandle m_OcclusionBindings, m_FilterBindings;
	};
}
