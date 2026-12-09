#pragma once

#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/Entity.h"
#include "Aster/Scene/TransformComponent.h"

#include <optional>

namespace Aster
{

	class Scene;

	struct SceneCameraSnapshot
	{
		Entity Owner;
		CameraComponent Camera;
		TransformComponent Transform;
	};

	// Read on the scene owner thread. Selects the first camera in creation order,
	// with an identity transform when absent. Values own no component references;
	// the opaque Owner must be rechecked before subsequent scene access.
	std::optional<SceneCameraSnapshot> GetSceneCamera(const Scene& scene);

}
