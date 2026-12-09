#pragma once

#include "Aster/Assets/ImageDecoder.h"
#include <array>
#include <glm/glm.hpp>

namespace Aster
{

	// Owned linear lat-long radiance. +Y is up, +X is u=0.5, +Z u=0.75;
	// the seam lies at -X. Rows run from north to south. Single-threaded creation;
	// subsequent const sampling may run concurrently. Alpha is retained but unused.
	class EnvironmentMap
	{
	public:
		explicit EnvironmentMap(HDRPixels radiance);
		EnvironmentMap(const EnvironmentMap&) = delete;
		EnvironmentMap& operator=(const EnvironmentMap&) = delete;
		EnvironmentMap(EnvironmentMap&&) = delete;
		EnvironmentMap& operator=(EnvironmentMap&&) = delete;
		const HDRPixels& GetRadiance() const
		{
			return m_Radiance;
		}
		const HDRPixels& GetRadianceMip(size_t level) const;
		size_t GetMipCount() const
		{
			return m_Mips.size() + 1;
		}
		size_t GetPayloadBytes() const;
		// Real SH order: 1, y, z, x, xy, yz, (3z*z-1), xz, (x*x-y*y).
		// Coefficients already include Lambert convolution divided by pi.
		const std::array<glm::vec3, 9>& GetDiffuseCoefficients() const
		{
			return m_Diffuse;
		}
		glm::vec3 SampleRadiance(glm::vec3 direction, float lod = 0) const;
		glm::vec3 SampleDiffuse(glm::vec3 normal) const;

	private:
		HDRPixels m_Radiance;
		std::vector<HDRPixels> m_Mips;
		std::array<glm::vec3, 9> m_Diffuse{};
	};

}
