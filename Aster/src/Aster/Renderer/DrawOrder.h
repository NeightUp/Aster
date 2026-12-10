#pragma once
#include <glm/glm.hpp>

namespace Aster
{
	// Finite bounds-center depth before perspective division. For Aster's standard
	// forward-Z perspective/orthographic projections, larger values are farther.
	// This orders primitives, not individual triangles or intersecting surfaces.
	double GetPrimitiveDrawDepth(glm::vec3 minimum, glm::vec3 maximum, const glm::mat4& world,
								 const glm::mat4& viewProjection);
}
