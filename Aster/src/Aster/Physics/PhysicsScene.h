#pragma once
#include "Aster/Physics/PhysicsComponents.h"
#include "Aster/Scene/Scene.h"
#include "Aster/Scene/TransformComponent.h"
#include <vector>

namespace Aster
{
	struct PhysicsBodyDefinition
	{
		Entity Handle;
		UUID ID;
		TransformComponent Transform;
		RigidBodyComponent Body;
		ColliderComponent Collider; // dimensions include absolute entity scale
	};
	inline constexpr size_t MaxPhysicsBodies = 4096;
	// Pure preflight: validates all bodies before a physics world is mutated.
	// A body requires RigidBody, Collider and Transform on the same entity.
	std::vector<PhysicsBodyDefinition> PreparePhysicsBodies(const Scene& scene);
}
