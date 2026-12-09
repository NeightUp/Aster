#pragma once
#include "Aster/Scene/RenderSettingsComponent.h"
#include "Aster/Scene/Scene.h"
#include <glm/glm.hpp>
#include <vector>

namespace Aster
{
	struct DirectionalLight
	{
		glm::vec3 DirectionToLight{0.35f, 0.75f, 1};
		glm::vec3 Radiance{3};
	};
	inline constexpr size_t MaxDirectionalLights = 4;
	// Creation order, at most four authored lights. Scenes without an authored
	// light retain the inspection key light; an explicit zero intensity disables it.
	std::vector<DirectionalLight> PrepareDirectionalLights(const Scene& scene);
	RenderSettingsComponent PrepareRenderSettings(const Scene& scene);
}
