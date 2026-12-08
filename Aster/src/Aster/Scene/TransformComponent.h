#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace Aster
{

	// Right-handed world: +Y up, camera forward -Z. Rotation is a quaternion.
	struct TransformComponent
	{
		glm::vec3 Position{0.0f};
		glm::quat Rotation{1.0f, 0.0f, 0.0f, 0.0f};
		glm::vec3 Scale{1.0f};

		glm::mat4 GetMatrix() const;
		glm::mat4 GetViewMatrix() const;
	};

}
