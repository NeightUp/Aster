#include "Aster/Assets/EnvironmentMap.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace Aster
{

	namespace
	{
		constexpr double Pi = std::numbers::pi;
		constexpr std::array<double, 9> Normalization{0.28209479177387814, 0.4886025119029199, 0.4886025119029199,
													  0.4886025119029199,  1.0925484305920792, 1.0925484305920792,
													  0.31539156525252005, 1.0925484305920792, 0.5462742152960396};
		glm::dvec3 Unit(glm::vec3 value)
		{
			for (int channel = 0; channel < 3; ++channel)
				if (!std::isfinite(value[channel]))
					throw std::invalid_argument("Environment direction must be finite");
			auto result = glm::dvec3(value);
			double length = glm::length(result);
			if (length == 0)
				throw std::invalid_argument("Environment direction must be nonzero");
			return result / length;
		}
		glm::vec3 Finite(glm::dvec3 value)
		{
			for (int channel = 0; channel < 3; ++channel)
				if (!std::isfinite(value[channel]) || std::abs(value[channel]) > std::numeric_limits<float>::max())
					throw std::invalid_argument("Environment lighting exceeds float range");
			return glm::vec3(value);
		}
		std::array<double, 9> Basis(glm::dvec3 direction)
		{
			double x = direction.x, y = direction.y, z = direction.z;
			return {1, y, z, x, x * y, y * z, 3 * z * z - 1, x * z, x * x - y * y};
		}
		HDRPixels Downsample(const HDRPixels& source)
		{
			HDRPixels result{std::max(1u, source.Width / 2), std::max(1u, source.Height / 2), {}};
			result.RGBA.resize(static_cast<size_t>(result.Width) * result.Height * 4, 1);
			for (uint32_t y = 0; y < result.Height; ++y)
			{
				double y0 = static_cast<double>(y) * source.Height / result.Height;
				double y1 = static_cast<double>(y + 1) * source.Height / result.Height;
				auto beginY = static_cast<uint32_t>(std::floor(y0));
				auto endY = std::min(source.Height, static_cast<uint32_t>(std::ceil(y1)));
				// A half-size footprint spans at most three source rows.
				std::array<double, 3> latitudeWeights{};
				for (uint32_t sy = beginY; sy < endY; ++sy)
					latitudeWeights[sy - beginY] =
						std::cos(Pi * std::max(y0, static_cast<double>(sy)) / source.Height) -
						std::cos(Pi * std::min(y1, static_cast<double>(sy + 1)) / source.Height);
				for (uint32_t x = 0; x < result.Width; ++x)
				{
					double x0 = static_cast<double>(x) * source.Width / result.Width;
					double x1 = static_cast<double>(x + 1) * source.Width / result.Width;
					auto beginX = static_cast<uint32_t>(std::floor(x0));
					auto endX = std::min(source.Width, static_cast<uint32_t>(std::ceil(x1)));
					glm::dvec3 color(0);
					double weight = 0;
					for (uint32_t sy = beginY; sy < endY; ++sy)
						for (uint32_t sx = beginX; sx < endX; ++sx)
						{
							double sampleWeight =
								(std::min(x1, static_cast<double>(sx + 1)) - std::max(x0, static_cast<double>(sx))) *
								latitudeWeights[sy - beginY];
							size_t offset = (static_cast<size_t>(sy) * source.Width + sx) * 4;
							color += glm::dvec3(source.RGBA[offset], source.RGBA[offset + 1], source.RGBA[offset + 2]) *
									 sampleWeight;
							weight += sampleWeight;
						}
					auto filtered = Finite(color / weight);
					size_t offset = (static_cast<size_t>(y) * result.Width + x) * 4;
					for (int channel = 0; channel < 3; ++channel)
						result.RGBA[offset + static_cast<size_t>(channel)] = filtered[channel];
				}
			}
			return result;
		}
		glm::dvec3 Sample(const HDRPixels& image, double u, double v)
		{
			double x = u * image.Width - 0.5, y = v * image.Height - 0.5;
			int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
			auto texel = [&](int column, int row)
			{
				int width = static_cast<int>(image.Width);
				column = (column % width + width) % width;
				row = std::clamp(row, 0, static_cast<int>(image.Height) - 1);
				size_t offset = (static_cast<size_t>(row) * image.Width + static_cast<size_t>(column)) * 4;
				return glm::dvec3(image.RGBA[offset], image.RGBA[offset + 1], image.RGBA[offset + 2]);
			};
			return glm::mix(glm::mix(texel(x0, y0), texel(x0 + 1, y0), x - std::floor(x)),
							glm::mix(texel(x0, y0 + 1), texel(x0 + 1, y0 + 1), x - std::floor(x)), y - std::floor(y));
		}
	}

	EnvironmentMap::EnvironmentMap(HDRPixels radiance) : m_Radiance(std::move(radiance))
	{
		const auto& image = m_Radiance;
		uint64_t pixels = static_cast<uint64_t>(image.Width) * image.Height;
		if (!image.Width || !image.Height || image.Width > 16384 || image.Height > 16384 || pixels > 16777216 ||
			pixels * 4 != image.RGBA.size())
			throw std::invalid_argument("Invalid or oversized environment image");
		for (size_t index = 0; index < image.RGBA.size(); ++index)
			if (!std::isfinite(image.RGBA[index]) || (index % 4 != 3 && image.RGBA[index] < 0))
				throw std::invalid_argument("Environment radiance must be finite and nonnegative");
		std::array<glm::dvec3, 9> coefficients{};
		for (uint32_t y = 0; y < image.Height; ++y)
		{
			double theta0 = Pi * y / image.Height, theta1 = Pi * (y + 1) / image.Height;
			double c0 = std::cos(theta0), c1 = std::cos(theta1);
			double s0 = std::sin(theta0), s1 = std::sin(theta1);
			double sin2 = (theta1 - theta0) / 2 - (std::sin(2 * theta1) - std::sin(2 * theta0)) / 4;
			double sin3 = c0 - c1 + (c1 * c1 * c1 - c0 * c0 * c0) / 3;
			double cos2Sin = (c0 * c0 * c0 - c1 * c1 * c1) / 3;
			double sin2Cos = (s1 * s1 * s1 - s0 * s0 * s0) / 3;
			for (uint32_t x = 0; x < image.Width; ++x)
			{
				double phi0 = 2 * Pi * (static_cast<double>(x) / image.Width - 0.5);
				double phi1 = 2 * Pi * (static_cast<double>(x + 1) / image.Width - 0.5);
				double delta = phi1 - phi0, integralCos = std::sin(phi1) - std::sin(phi0);
				double integralSin = std::cos(phi0) - std::cos(phi1);
				double cosSquared = delta / 2 + (std::sin(2 * phi1) - std::sin(2 * phi0)) / 4;
				double sinSquared = delta - cosSquared;
				double cosSin = (std::sin(phi1) * std::sin(phi1) - std::sin(phi0) * std::sin(phi0)) / 2;
				double solidAngle = delta * (c0 - c1);
				// Integrate each SH polynomial over the entire spherical texel,
				// rather than treating polar texels as equally weighted point samples.
				std::array<double, 9> weights{solidAngle,
											  delta * (c0 * c0 - c1 * c1) / 2,
											  sin2 * integralSin,
											  sin2 * integralCos,
											  sin2Cos * integralCos,
											  sin2Cos * integralSin,
											  3 * sin3 * sinSquared - solidAngle,
											  sin3 * cosSin,
											  sin3 * cosSquared - cos2Sin * delta};
				size_t offset = (static_cast<size_t>(y) * image.Width + x) * 4;
				glm::dvec3 color(image.RGBA[offset], image.RGBA[offset + 1], image.RGBA[offset + 2]);
				for (size_t coefficient = 0; coefficient < weights.size(); ++coefficient)
					coefficients[coefficient] += color * weights[coefficient] * Normalization[coefficient];
			}
		}
		for (size_t index = 0; index < m_Diffuse.size(); ++index)
		{
			double convolution = index == 0 ? 1 : (index <= 3 ? 2.0 / 3 : 0.25);
			m_Diffuse[index] = Finite(coefficients[index] * convolution);
		}
		while (GetRadianceMip(m_Mips.size()).Width > 1 || GetRadianceMip(m_Mips.size()).Height > 1)
			m_Mips.push_back(Downsample(GetRadianceMip(m_Mips.size())));
	}

	const HDRPixels& EnvironmentMap::GetRadianceMip(size_t level) const
	{
		return level == 0 ? m_Radiance : m_Mips.at(level - 1);
	}

	size_t EnvironmentMap::GetPayloadBytes() const
	{
		size_t bytes =
			sizeof(EnvironmentMap) + m_Radiance.RGBA.capacity() * sizeof(float) + m_Mips.capacity() * sizeof(HDRPixels);
		for (const auto& image : m_Mips)
			bytes += image.RGBA.capacity() * sizeof(float);
		return bytes;
	}

	glm::vec3 EnvironmentMap::SampleRadiance(glm::vec3 direction, float lod) const
	{
		if (!std::isfinite(lod))
			throw std::invalid_argument("Environment mip level must be finite");
		auto unit = Unit(direction);
		double u = 0.5 + std::atan2(unit.z, unit.x) / (2 * Pi);
		double v = std::acos(std::clamp(unit.y, -1.0, 1.0)) / Pi;
		float level = std::clamp(lod, 0.0f, static_cast<float>(m_Mips.size()));
		auto lower = static_cast<size_t>(std::floor(level));
		double fraction = level - static_cast<double>(lower);
		auto color = Sample(GetRadianceMip(lower), u, v);
		if (fraction > 0)
			color = glm::mix(color, Sample(GetRadianceMip(lower + 1), u, v), fraction);
		return Finite(color);
	}

	glm::vec3 EnvironmentMap::SampleDiffuse(glm::vec3 normal) const
	{
		auto basis = Basis(Unit(normal));
		glm::dvec3 result(0);
		for (size_t index = 0; index < basis.size(); ++index)
			result += glm::dvec3(m_Diffuse[index]) * (basis[index] * Normalization[index]);
		// Low-order SH may ring below zero around concentrated light sources.
		return Finite(glm::max(result, glm::dvec3(0)));
	}

}
