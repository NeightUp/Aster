#pragma once

#include <map>
#include <nvrhi/nvrhi.h>
#include <utility>

namespace Aster
{

	// Records the HDR display pass. Device and textures outlive queued commands;
	// callers serialize resource replacement with GPU execution. Scene/UI rendering
	// happens before/after this pass respectively. Exposure is in photographic stops.
	class ToneMapper
	{
	public:
		explicit ToneMapper(nvrhi::IDevice* device);
		void Draw(nvrhi::ICommandList* commands, nvrhi::ITexture* source, nvrhi::IFramebuffer* destination,
				  float exposure = 0);
		void VerifyReadback();

	private:
		nvrhi::DeviceHandle m_Device;
		nvrhi::ShaderHandle m_VertexShader, m_PixelShader;
		nvrhi::BindingLayoutHandle m_Layout;
		nvrhi::SamplerHandle m_Sampler;
		std::map<std::pair<nvrhi::Format, nvrhi::Format>, nvrhi::GraphicsPipelineHandle> m_Pipelines;
	};

}
