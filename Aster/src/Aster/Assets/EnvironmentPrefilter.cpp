#include "Aster/Assets/EnvironmentPrefilter.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace Aster
{

	namespace
	{
		constexpr uint64_t MaxWork = 33554432;
		float FootprintLOD(const EnvironmentMap& source, glm::dvec3 direction, double solidAngle)
		{
			const auto& image = source.GetRadiance();
			double latitude = std::max(std::sqrt(std::max(0.0, 1 - direction.y * direction.y)),
									   std::sin(std::numbers::pi / (2 * image.Height)));
			double texelAngle =
				2 * std::numbers::pi * std::numbers::pi * latitude / (double(image.Width) * image.Height);
			return static_cast<float>(0.5 * std::log2(solidAngle / texelAngle));
		}
		void ValidateSamples(uint32_t samples)
		{
			if (samples < 16 || samples > 4096)
				throw std::invalid_argument("Environment sampling count must be in [16,4096]");
		}
		void ValidateSize(uint32_t edge, uint32_t samples)
		{
			ValidateSamples(samples);
			if (edge < 2 || edge > 256 || (edge & (edge - 1)))
				throw std::invalid_argument("Environment bake edge must be a power of two in [2,256]");
		}
		double RadicalInverse(uint32_t value)
		{
			double result = 0, weight = 0.5;
			while (value)
			{
				if (value & 1)
					result += weight;
				weight *= 0.5;
				value >>= 1;
			}
			return result;
		}
		glm::dvec3 HalfVector(uint32_t sample, uint32_t count, double roughness)
		{
			double alpha = roughness * roughness, xi = RadicalInverse(sample);
			double cosine = std::sqrt((1 - xi) / (1 + (alpha * alpha - 1) * xi));
			double sine = std::sqrt(std::max(0.0, 1 - cosine * cosine));
			double phi = 2 * std::numbers::pi * sample / count;
			return {sine * std::cos(phi), sine * std::sin(phi), cosine};
		}
	}

	glm::vec3 EnvironmentCubeDirection(uint32_t face, glm::vec2 uv)
	{
		if (face >= 6 || !std::isfinite(uv.x) || !std::isfinite(uv.y) || uv.x < 0 || uv.x > 1 || uv.y < 0 || uv.y > 1)
			throw std::invalid_argument("Invalid environment cube face or UV");
		float u = 2 * uv.x - 1, v = 2 * uv.y - 1;
		const std::array<glm::vec3, 6> directions{
			{{1, -v, -u}, {-1, -v, u}, {u, 1, v}, {u, -1, -v}, {u, -v, 1}, {-u, -v, -1}}};
		return glm::normalize(directions[face]);
	}

	std::vector<EnvironmentCubeLevel> PrefilterEnvironment(const EnvironmentMap& source, uint32_t edge,
														   uint32_t samples)
	{
		ValidateSize(edge, samples);
		uint64_t work = 0;
		uint32_t levels = 0;
		for (uint32_t size = edge; size; size /= 2, ++levels)
			work += uint64_t(6) * size * size * (size == edge ? 1 : samples);
		if (work > MaxWork)
			throw std::invalid_argument("Environment prefilter work budget exceeded");
		std::vector<EnvironmentCubeLevel> result(levels);
		const bool constant = source.GetRadiance().Width == 1 && source.GetRadiance().Height == 1;
		uint32_t size = edge;
		for (uint32_t level = 0; level < levels; ++level, size /= 2)
		{
			double roughness = static_cast<double>(level) / (levels - 1);
			std::vector<glm::dvec3> halfVectors;
			halfVectors.reserve(samples);
			if (level && !constant)
				for (uint32_t sample = 0; sample < samples; ++sample)
					halfVectors.push_back(HalfVector(sample, samples, roughness));
			for (uint32_t face = 0; face < 6; ++face)
			{
				auto& image = result[level][face];
				image = {size, size, std::vector<float>(static_cast<size_t>(size) * size * 4, 1)};
				for (uint32_t y = 0; y < size; ++y)
					for (uint32_t x = 0; x < size; ++x)
					{
						auto normal = glm::dvec3(EnvironmentCubeDirection(
							face, {(static_cast<float>(x) + 0.5f) / static_cast<float>(size),
								   (static_cast<float>(y) + 0.5f) / static_cast<float>(size)}));
						glm::dvec3 color(0);
						if (!level || constant)
						{
							double major = std::max({std::abs(normal.x), std::abs(normal.y), std::abs(normal.z)});
							color = source.SampleRadiance(
								glm::vec3(normal),
								FootprintLOD(source, normal, 4 * major * major * major / (double(size) * size)));
						}
						else
						{
							auto up = std::abs(normal.z) < 0.999 ? glm::dvec3(0, 0, 1) : glm::dvec3(1, 0, 0);
							auto tangent = glm::normalize(glm::cross(up, normal));
							auto bitangent = glm::cross(normal, tangent);
							double weight = 0;
							for (auto localHalf : halfVectors)
							{
								auto half = tangent * localHalf.x + bitangent * localHalf.y + normal * localHalf.z;
								auto light = 2 * glm::dot(normal, half) * half - normal;
								double nl = glm::dot(normal, light);
								if (nl > 0)
								{
									double alpha2 = roughness * roughness * roughness * roughness;
									double denominator = localHalf.z * localHalf.z * (alpha2 - 1) + 1;
									// V=N, so the GGX half-vector PDF transforms to D/4 for L.
									double sampleAngle =
										4 * std::numbers::pi * denominator * denominator / (samples * alpha2);
									color += glm::dvec3(source.SampleRadiance(
												 glm::vec3(light), FootprintLOD(source, light, sampleAngle))) *
											 nl;
									weight += nl;
								}
							}
							color /= weight; // The first half-vector is always the surface normal.
						}
						size_t offset = (static_cast<size_t>(y) * size + x) * 4;
						for (int channel = 0; channel < 3; ++channel)
						{
							if (!std::isfinite(color[channel]) || color[channel] < 0 ||
								color[channel] > std::numeric_limits<float>::max())
								throw std::invalid_argument("Prefiltered environment exceeds float range");
							image.RGBA[offset + static_cast<size_t>(channel)] = static_cast<float>(color[channel]);
						}
					}
			}
		}
		return result;
	}

	glm::vec2 IntegrateEnvironmentBRDF(float ndotv, float roughness, uint32_t samples)
	{
		ValidateSamples(samples);
		if (!std::isfinite(ndotv) || ndotv <= 0 || ndotv > 1 || !std::isfinite(roughness) || roughness < 0 ||
			roughness > 1)
			throw std::invalid_argument("Invalid GGX BRDF integration angles or roughness");
		double nv = ndotv, alpha2 = std::pow(static_cast<double>(roughness), 4);
		glm::dvec3 view(std::sqrt(1 - nv * nv), 0, nv);
		glm::dvec2 result(0);
		for (uint32_t sample = 0; sample < samples; ++sample)
		{
			auto half = HalfVector(sample, samples, roughness);
			double vh = std::max(glm::dot(view, half), 0.0);
			auto light = 2 * vh * half - view;
			double nl = light.z, nh = half.z;
			if (nl <= 0 || nh <= 0)
				continue;
			double denominator =
				nl * std::sqrt(nv * nv * (1 - alpha2) + alpha2) + nv * std::sqrt(nl * nl * (1 - alpha2) + alpha2);
			double weight = 2 * vh * nl / (nh * denominator);
			double fresnel = std::pow(std::clamp(1 - vh, 0.0, 1.0), 5);
			result += glm::dvec2(1 - fresnel, fresnel) * weight;
		}
		return glm::vec2(result / static_cast<double>(samples));
	}

	HDRPixels BuildEnvironmentBRDF(uint32_t edge, uint32_t samples)
	{
		ValidateSize(edge, samples);
		if (uint64_t(edge) * edge * samples > MaxWork)
			throw std::invalid_argument("Environment BRDF work budget exceeded");
		HDRPixels result{edge, edge, std::vector<float>(static_cast<size_t>(edge) * edge * 4, 0)};
		for (uint32_t y = 0; y < edge; ++y)
			for (uint32_t x = 0; x < edge; ++x)
			{
				auto integral =
					IntegrateEnvironmentBRDF((static_cast<float>(x) + 0.5f) / static_cast<float>(edge),
											 (static_cast<float>(y) + 0.5f) / static_cast<float>(edge), samples);
				size_t offset = (static_cast<size_t>(y) * edge + x) * 4;
				result.RGBA[offset] = integral.x;
				result.RGBA[offset + 1] = integral.y;
				result.RGBA[offset + 3] = 1;
			}
		return result;
	}

}
