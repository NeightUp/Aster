#include "Aster/Scene/ShadowCamera.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <limits>
#include <stdexcept>

namespace Aster
{
	glm::mat4 FitDirectionalShadow(glm::vec3 minimum, glm::vec3 maximum, glm::vec3 directionToLight,
								   uint32_t resolution)
	{
		if (resolution < 16 || resolution > 4096 || (resolution & (resolution - 1)))
			throw std::invalid_argument("Shadow resolution must be a power of two in [16,4096]");
		for (int channel = 0; channel < 3; ++channel)
			if (!std::isfinite(minimum[channel]) || !std::isfinite(maximum[channel]) ||
				minimum[channel] > maximum[channel] || std::abs(minimum[channel]) > 1e8f ||
				std::abs(maximum[channel]) > 1e8f || !std::isfinite(directionToLight[channel]))
				throw std::invalid_argument("Invalid directional shadow bounds or direction");
		auto direction = glm::dvec3(directionToLight);
		double length = glm::length(direction);
		if (length == 0)
			throw std::invalid_argument("Shadow light direction must be nonzero");
		direction /= length;
		auto low = glm::dvec3(minimum), high = glm::dvec3(maximum);
		auto center = (low + high) * 0.5;
		double radius = std::max(glm::length(high - low) * 0.5, 0.01);
		auto up = std::abs(direction.y) < 0.99 ? glm::dvec3(0, 1, 0) : glm::dvec3(0, 0, 1);
		auto view = glm::lookAtRH(center + direction * (radius + 1), center, up);
		glm::dvec3 lightMin(std::numeric_limits<double>::max()), lightMax(std::numeric_limits<double>::lowest());
		for (int corner = 0; corner < 8; ++corner)
		{
			auto point = glm::dvec3(view * glm::dvec4(corner & 1 ? high.x : low.x, corner & 2 ? high.y : low.y,
													  corner & 4 ? high.z : low.z, 1));
			lightMin = glm::min(lightMin, point);
			lightMax = glm::max(lightMax, point);
		}
		auto span = glm::max(lightMax - lightMin, glm::dvec3(0.01));
		// Four texels cover the filter radius plus center snapping at both edges.
		for (int axis = 0; axis < 2; ++axis)
		{
			double extent = span[axis] / (1 - 8.0 / resolution);
			double texel = extent / resolution;
			double midpoint = std::round((lightMin[axis] + lightMax[axis]) * 0.5 / texel) * texel;
			lightMin[axis] = midpoint - extent * 0.5;
			lightMax[axis] = midpoint + extent * 0.5;
		}
		double margin = std::max(span.z * 0.01, 0.01);
		auto projection = glm::orthoRH_ZO(lightMin.x, lightMax.x, lightMin.y, lightMax.y,
										  std::max(0.001, -lightMax.z - margin), -lightMin.z + margin);
		for (int column = 0; column < 4; ++column)
			projection[column][1] *= -1;
		auto matrix = projection * view;
		// Anchor the final grid to world origin, rather than letting the view's
		// moving center drag the texel grid continuously with the scene bounds.
		for (int axis = 0; axis < 2; ++axis)
		{
			double origin = matrix[3][axis] * resolution * 0.5;
			matrix[3][axis] += (std::round(origin) - origin) * 2 / resolution;
		}
		glm::mat4 result(matrix);
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
				if (!std::isfinite(result[column][row]))
					throw std::invalid_argument("Shadow camera exceeds float range");
		return result;
	}
}
