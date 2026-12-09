#pragma once
#include "Aster/Physics/PhysicsScene.h"
#include <memory>

namespace Aster
{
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
		void MoveKinematic(Entity entity, glm::vec3 position, glm::quat rotation);

	private:
		class Impl;
		std::unique_ptr<Impl> m_Impl;
	};
}
