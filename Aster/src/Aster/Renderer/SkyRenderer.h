#pragma once

#include <glm/glm.hpp>
#include <map>
#include <nvrhi/nvrhi.h>

namespace Aster
{

	// Perspective HDR background pass. Record after clearing color/depth and
	// before scene meshes. Uses the public camera convention; never writes depth.
	// The owning context outlives the renderer and all queued resources.
	class SkyRenderer
	{
	public:
		explicit SkyRenderer(nvrhi::IDevice* device);
		void Draw(nvrhi::ICommandList* commands, nvrhi::IFramebuffer* framebuffer, nvrhi::ITexture* radiance,
				  const glm::mat4& viewProjection, glm::vec3 eye, float intensity = 1, float rotation = 0);
		void VerifyReadback();

	private:
		nvrhi::DeviceHandle m_Device;
		nvrhi::ShaderHandle m_VertexShader, m_PixelShader;
		nvrhi::BindingLayoutHandle m_Layout;
		nvrhi::SamplerHandle m_Sampler;
		std::map<nvrhi::Format, nvrhi::GraphicsPipelineHandle> m_Pipelines;
	};

}
