#include "Aster/Renderer/DrawOrder.h"
#include <cmath>
#include <stdexcept>

namespace Aster
{
	double GetPrimitiveDrawDepth(glm::vec3 minimum, glm::vec3 maximum, const glm::mat4& world,
								 const glm::mat4& viewProjection)
	{
		for (int axis = 0; axis < 3; ++axis)
			if (!std::isfinite(minimum[axis]) || !std::isfinite(maximum[axis]) || minimum[axis] > maximum[axis])
				throw std::invalid_argument("Draw bounds must be ordered and finite");
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
				if (!std::isfinite(world[column][row]) || !std::isfinite(viewProjection[column][row]))
					throw std::invalid_argument("Draw transforms must be finite");
		const auto center = (glm::dvec3(minimum) + glm::dvec3(maximum)) * 0.5;
		const auto clip = glm::dmat4(viewProjection) * glm::dmat4(world) * glm::dvec4(center, 1);
		if (!std::isfinite(clip.z))
			throw std::invalid_argument("Draw depth exceeds its finite range");
		return clip.z;
	}
}
