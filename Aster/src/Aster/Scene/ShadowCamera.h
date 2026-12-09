#pragma once
#include <cstdint>
#include <glm/glm.hpp>

namespace Aster
{
	// GPU-independent orthographic directional-light camera fit to world bounds.
	// Uses public camera convention: +Y up, depth [0,1], positive Vulkan Y flip.
	// Includes a filter border and anchors the projected world origin to texels.
	glm::mat4 FitDirectionalShadow(glm::vec3 minimum, glm::vec3 maximum, glm::vec3 directionToLight,
								   uint32_t resolution = 1024);
}
