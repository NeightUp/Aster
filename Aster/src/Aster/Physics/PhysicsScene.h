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
	// Single-threaded scene edits, independent of a PhysicsWorld. Adds an identity
	// Transform only when absent. Validation/allocation failure restores previous
	// values and removes tentative additions without replacing existing handles.
	void SetPhysicsBody(Scene& scene, Entity entity, const RigidBodyComponent& body, const ColliderComponent& collider);
	// Removes both body and collider; leaves the entity's Transform intact.
	// The physics adapter observes removal on its next synchronization.
	bool RemovePhysicsBody(Scene& scene, Entity entity);
}
