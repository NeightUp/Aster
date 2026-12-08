#pragma once

#include <cstdint>

namespace Aster
{

	class Scene;

	// Opaque, process-local identity. This value never owns or dereferences a Scene.
	// Persistence will use a separate asset/entity UUID mapping.
	class Entity
	{
	public:
		Entity() = default;
		bool operator==(const Entity&) const = default;

	private:
		friend class Scene;
		Entity(uint64_t sceneID, uint64_t entityID) : m_SceneID(sceneID), m_EntityID(entityID)
		{
		}

		uint64_t m_SceneID = 0;
		uint64_t m_EntityID = 0;
	};

} // namespace Aster
