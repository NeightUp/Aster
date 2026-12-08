#include "Aster/Scene/Scene.h"

#include <algorithm>
#include <atomic>
#include <limits>

namespace Aster
{

	namespace
	{
		uint64_t AllocateSceneID()
		{
			static std::atomic<uint64_t> s_NextID{1};
			uint64_t current = s_NextID.load(std::memory_order_relaxed);
			for (;;)
			{
				if (current == std::numeric_limits<uint64_t>::max())
					throw std::overflow_error("Scene identity space exhausted");
				if (s_NextID.compare_exchange_weak(current, current + 1, std::memory_order_relaxed))
					return current;
			}
		}
	} // namespace

	Scene::Scene() : m_SceneID(AllocateSceneID())
	{
	}

	Entity Scene::CreateEntity(std::string name)
	{
		if (m_NextEntityID == std::numeric_limits<uint64_t>::max())
			throw std::overflow_error("Entity identity space exhausted");

		Entity entity(m_SceneID, m_NextEntityID++);
		m_Entities.insert(entity.m_EntityID);
		try
		{
			AddComponent<TagComponent>(entity, std::move(name));
		}
		catch (...)
		{
			m_Entities.erase(entity.m_EntityID);
			throw;
		}
		return entity;
	}

	bool Scene::DestroyEntity(Entity entity)
	{
		if (!IsAlive(entity))
			return false;
		for (auto& [type, storage] : m_Storages)
		{
			(void)type;
			storage->Erase(entity.m_EntityID);
		}
		m_Entities.erase(entity.m_EntityID);
		return true;
	}

	bool Scene::IsAlive(Entity entity) const noexcept
	{
		return entity.m_SceneID == m_SceneID && m_Entities.contains(entity.m_EntityID);
	}

	std::vector<Entity> Scene::GetEntities() const
	{
		std::vector<uint64_t> identities(m_Entities.begin(), m_Entities.end());
		std::sort(identities.begin(), identities.end());
		std::vector<Entity> result;
		result.reserve(identities.size());
		for (uint64_t identity : identities)
			result.push_back(Entity(m_SceneID, identity));
		return result;
	}

	void Scene::RequireAlive(Entity entity) const
	{
		if (!IsAlive(entity))
			throw std::invalid_argument("Entity is invalid, destroyed, or belongs to another scene");
	}

} // namespace Aster
