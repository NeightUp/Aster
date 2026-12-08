#pragma once

#include <glm/glm.hpp>

namespace Aster
{

	struct CameraComponent
	{
		float VerticalFovRadians = glm::radians(60.0f);
		float NearClip = 0.1f;
		float FarClip = 1000.0f;

		// Right-handed, depth [0,1], Y flipped for a positive-height Vulkan viewport.
		glm::mat4 GetProjection(float aspectRatio) const;
	};

}
