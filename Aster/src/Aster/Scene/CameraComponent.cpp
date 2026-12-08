#include "Aster/Scene/CameraComponent.h"

#include <glm/ext/matrix_clip_space.hpp>

#include <cmath>
#include <numbers>
#include <stdexcept>

namespace Aster
{

	glm::mat4 CameraComponent::GetProjection(float aspectRatio) const
	{
		if (!std::isfinite(aspectRatio) || aspectRatio <= 0.0f || !std::isfinite(VerticalFovRadians) ||
			VerticalFovRadians <= 0.0f || VerticalFovRadians >= std::numbers::pi_v<float> || !std::isfinite(NearClip) ||
			!std::isfinite(FarClip) || NearClip <= 0.0f || FarClip <= NearClip)
			throw std::invalid_argument("Camera requires finite positive aspect/near, far > near, and FOV in (0,pi)");
		auto projection = glm::perspectiveRH_ZO(VerticalFovRadians, aspectRatio, NearClip, FarClip);
		projection[1][1] *= -1.0f;
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
				if (!std::isfinite(projection[column][row]))
					throw std::invalid_argument("Camera projection exceeds finite matrix range");
		return projection;
	}

}
