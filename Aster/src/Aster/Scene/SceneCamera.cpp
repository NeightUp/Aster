#include "Aster/Scene/SceneCamera.h"

#include "Aster/Scene/Scene.h"

namespace Aster
{

	std::optional<SceneCameraSnapshot> GetSceneCamera(const Scene& scene)
	{
		for (auto entity : scene.GetEntities())
			if (scene.HasComponent<CameraComponent>(entity))
				return SceneCameraSnapshot{entity, scene.GetComponent<CameraComponent>(entity),
										   scene.HasComponent<TransformComponent>(entity)
											   ? scene.GetComponent<TransformComponent>(entity)
											   : TransformComponent{}};
		return std::nullopt;
	}

}
