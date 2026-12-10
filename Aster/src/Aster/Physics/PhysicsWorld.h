#pragma once
#include "Aster/Physics/PhysicsScene.h"
#include <memory>
#include <optional>
#include <vector>

namespace Aster
{
	struct PhysicsRayHit
	{
		Entity Handle;
		float Fraction = 0;
		glm::vec3 Position{0};
		glm::vec3 Normal{0};
	};
	// Single-threaded world bound to a scene that must outlive it. Jolt stays
	// private. Structural edits synchronize before the next fixed Step; destroyed
	// or foreign handles are rejected by all body commands. Definitions may be
	// edited between steps; shape/body changes rebuild that body.
	class PhysicsWorld
	{
	public:
		static constexpr float FixedDelta = 1.0f / 60.0f;
		explicit PhysicsWorld(Scene& scene);
		~PhysicsWorld();
		PhysicsWorld(const PhysicsWorld&) = delete;
		PhysicsWorld& operator=(const PhysicsWorld&) = delete;
		void Synchronize();
		void Step();
		size_t GetBodyCount() const;
		glm::vec3 GetLinearVelocity(Entity entity) const;
		void SetLinearVelocity(Entity entity, glm::vec3 velocity);
		void AddImpulse(Entity entity, glm::vec3 impulse);
		// World-space angular velocity in radians/second (length <=1000), or
		// dynamic angular impulse in kg*m^2/s (components within +/-1000000).
		// Like linear commands, these require an already synchronized live body.
		glm::vec3 GetAngularVelocity(Entity entity) const;
		void SetAngularVelocity(Entity entity, glm::vec3 velocity);
		void AddAngularImpulse(Entity entity, glm::vec3 impulse);
		void MoveKinematic(Entity entity, glm::vec3 position, glm::quat rotation);
		// Closest solid/sensor hit on origin + fraction * displacement. Synchronizes
		// scene edits first; no simulation tick. A miss returns nullopt.
		std::optional<PhysicsRayHit> RayCast(glm::vec3 origin, glm::vec3 displacement);
		// Solid and sensor overlaps, once per body in entity creation order. Uses
		// narrow-phase collider geometry and Jolt's contact tolerance. Synchronizes
		// edits without advancing simulation. Radius is in [0.001,10000] metres;
		// the query bounds must stay within +/-1000000 on every axis.
		std::vector<Entity> OverlapSphere(glm::vec3 center, float radius);
		// Current collider overlaps with self excluded, including sleeping/static
		// bodies and sensors. Synchronizes edits; does not tick or run callbacks.
		std::vector<Entity> OverlapBody(Entity entity);

	private:
		class Impl;
		std::unique_ptr<Impl> m_Impl;
	};
}
