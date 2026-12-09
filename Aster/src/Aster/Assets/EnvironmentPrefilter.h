#pragma once

#include "Aster/Assets/EnvironmentMap.h"

namespace Aster
{

	// Vulkan cube order: +X, -X, +Y, -Y, +Z, -Z. UVs run left/right,
	// top/bottom in [0,1]. Mip levels increase linearly in perceptual roughness.
	using EnvironmentCubeLevel = std::array<HDRPixels, 6>;
	glm::vec3 EnvironmentCubeDirection(uint32_t face, glm::vec2 uv);
	std::vector<EnvironmentCubeLevel> PrefilterEnvironment(const EnvironmentMap& source, uint32_t edge = 64,
														   uint32_t samples = 256);
	// Split-sum GGX integral, correlated Smith visibility: F0 * result.x + result.y.
	// NdotV is in (0,1], roughness in [0,1]. Uses deterministic Hammersley samples.
	glm::vec2 IntegrateEnvironmentBRDF(float ndotv, float roughness, uint32_t samples = 256);
	// RG = integral scale/bias, BA = 0/1; x=NdotV, y=roughness, texel-centered.
	HDRPixels BuildEnvironmentBRDF(uint32_t edge = 128, uint32_t samples = 256);

}
