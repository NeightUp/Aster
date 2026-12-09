#pragma once

#include "Aster/Assets/EnvironmentMap.h"
#include <nvrhi/nvrhi.h>

namespace Aster
{

	// Context-owned immutable GPU environment. Creation uploads between serialized
	// frames; the Vulkan context outlives these resources. Share one BRDF table per
	// context and one prefiltered cube per source asset. Shader values stay linear.
	class EnvironmentTextures
	{
	public:
		static nvrhi::TextureHandle CreateBRDF(nvrhi::IDevice* device);
		EnvironmentTextures(nvrhi::IDevice* device, const EnvironmentMap& source, nvrhi::ITexture* brdf);
		nvrhi::ITexture* GetSpecular() const
		{
			return m_Specular;
		}
		nvrhi::ITexture* GetBRDF() const
		{
			return m_BRDF;
		}
		nvrhi::ITexture* GetRadiance() const
		{
			return m_Radiance;
		}
		uint32_t GetMipLevels() const
		{
			return m_Specular->getDesc().mipLevels;
		}

	private:
		nvrhi::TextureHandle m_Specular, m_BRDF, m_Radiance;
	};

}
