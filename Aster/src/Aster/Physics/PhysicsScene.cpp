#include "Aster/Physics/PhysicsScene.h"

namespace Aster
{
	std::vector<PhysicsBodyDefinition> PreparePhysicsBodies(const Scene& scene)
	{
		std::vector<PhysicsBodyDefinition> result;
		for (auto entity : scene.GetEntities())
		{
			bool body = scene.HasComponent<RigidBodyComponent>(entity),
				 collider = scene.HasComponent<ColliderComponent>(entity);
			if (!body && !collider)
				continue;
			if (!body || !collider || !scene.HasComponent<TransformComponent>(entity))
				throw std::invalid_argument("Physics entities require RigidBody, Collider and Transform together");
			if (result.size() == MaxPhysicsBodies)
				throw std::invalid_argument("Scene exceeds the 4096-body physics limit");
			PhysicsBodyDefinition definition{
				entity, scene.GetUUID(entity), scene.GetComponent<TransformComponent>(entity),
				scene.GetComponent<RigidBodyComponent>(entity), scene.GetComponent<ColliderComponent>(entity)};
			definition.Body.Validate();
			definition.Collider.Validate();
			(void)definition.Transform.GetMatrix();
			definition.Transform.Rotation = glm::normalize(definition.Transform.Rotation);
			auto scale = glm::abs(definition.Transform.Scale);
			for (int channel = 0; channel < 3; ++channel)
				if (scale[channel] == 0 || std::abs(definition.Transform.Position[channel]) > 1000000)
					throw std::invalid_argument("Physics requires nonzero scale and positions within +/-1000000");
			if (definition.Collider.Shape == ColliderShape::Box)
			{
				definition.Collider.HalfExtents *= scale;
				definition.Collider.Radius = definition.Collider.HalfHeight = 0.5f;
			}
			else
			{
				if (scale.x != scale.y || scale.x != scale.z)
					throw std::invalid_argument("Sphere and capsule colliders require uniform absolute scale");
				definition.Collider.Radius *= scale.x;
				definition.Collider.HalfExtents = glm::vec3(0.5f);
				if (definition.Collider.Shape == ColliderShape::Capsule)
					definition.Collider.HalfHeight *= scale.y;
				else
					definition.Collider.HalfHeight = 0.5f;
			}
			definition.Collider.Validate();
			result.push_back(definition);
		}
		return result;
	}
}
