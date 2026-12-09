#include "Aster/Scene/SceneLighting.h"
#include "Aster/Scene/DirectionalLightComponent.h"
#include "Aster/Scene/TransformComponent.h"

namespace Aster
{
	RenderSettingsComponent PrepareRenderSettings(const Scene& scene)
	{
		RenderSettingsComponent result;
		bool found = false;
		for (auto entity : scene.GetEntities())
			if (scene.HasComponent<RenderSettingsComponent>(entity))
			{
				if (found)
					throw std::invalid_argument("Scene supports only one render settings component");
				result = scene.GetComponent<RenderSettingsComponent>(entity);
				result.Validate();
				found = true;
			}
		return result;
	}

	std::vector<DirectionalLight> PrepareDirectionalLights(const Scene& scene)
	{
		std::vector<DirectionalLight> result;
		for (auto entity : scene.GetEntities())
			if (scene.HasComponent<DirectionalLightComponent>(entity))
			{
				if (result.size() == MaxDirectionalLights)
					throw std::invalid_argument("Scene supports at most four directional lights");
				const auto& light = scene.GetComponent<DirectionalLightComponent>(entity);
				light.Validate();
				glm::vec3 direction(0, 0, 1);
				if (scene.HasComponent<TransformComponent>(entity))
				{
					const auto& transform = scene.GetComponent<TransformComponent>(entity);
					(void)transform.GetMatrix();
					direction = glm::normalize(transform.Rotation) * direction;
				}
				result.push_back({direction, light.Color * light.Intensity});
			}
		if (result.empty())
			result.push_back({});
		return result;
	}
}
