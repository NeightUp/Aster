#include "Aster/Scene/TransformComponent.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <stdexcept>

namespace Aster
{

	glm::mat4 TransformComponent::GetMatrix() const
	{
		for (int index = 0; index < 3; ++index)
			if (!std::isfinite(Position[index]) || !std::isfinite(Scale[index]))
				throw std::invalid_argument("Transform position and scale must be finite");
		for (int index = 0; index < 4; ++index)
			if (!std::isfinite(Rotation[index]))
				throw std::invalid_argument("Transform rotation must be finite");
		float length = glm::length(Rotation);
		if (!std::isfinite(length) || length < 1e-6f)
			throw std::invalid_argument("Transform rotation quaternion must have nonzero finite length");
		return glm::translate(glm::mat4(1.0f), Position) * glm::mat4_cast(Rotation / length) *
			   glm::scale(glm::mat4(1.0f), Scale);
	}

	glm::mat4 TransformComponent::GetViewMatrix() const
	{
		auto matrix = GetMatrix();
		float determinant = glm::determinant(matrix);
		if (!std::isfinite(determinant) || std::abs(determinant) < 1e-6f)
			throw std::invalid_argument("Camera transform must be invertible");
		return glm::inverse(matrix);
	}

}
