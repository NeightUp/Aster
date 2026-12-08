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
		UUID id;
		do
		{
			id = UUID::Generate();
		} while (m_EntityByUUID.contains(id));
		return CreateEntityWithUUID(id, std::move(name));
	}

	Entity Scene::CreateEntityWithUUID(UUID id, std::string name)
	{
		if (id.IsNil())
			throw std::invalid_argument("Entity UUID must not be nil");
		if (m_EntityByUUID.contains(id))
			throw std::invalid_argument("Entity UUID already exists in scene");
		if (m_NextEntityID == std::numeric_limits<uint64_t>::max())
			throw std::overflow_error("Entity identity space exhausted");

		Entity entity(m_SceneID, m_NextEntityID++);
		m_Entities.emplace(entity.m_EntityID, id);
		try
		{
			m_EntityByUUID.emplace(id, entity.m_EntityID);
			AddComponent<TagComponent>(entity, std::move(name));
		}
		catch (...)
		{
			m_EntityByUUID.erase(id);
			m_Entities.erase(entity.m_EntityID);
			throw;
		}
		return entity;
	}

	UUID Scene::GetUUID(Entity entity) const
	{
		RequireAlive(entity);
		return m_Entities.at(entity.m_EntityID);
	}

	Entity Scene::FindEntity(UUID id) const
	{
		auto position = m_EntityByUUID.find(id);
		return position == m_EntityByUUID.end() ? Entity{} : Entity(m_SceneID, position->second);
	}

	std::vector<std::type_index> Scene::GetComponentTypes(Entity entity) const
	{
		RequireAlive(entity);
		std::vector<std::type_index> result;
		for (const auto& [type, storage] : m_Storages)
			if (storage->Contains(entity.m_EntityID))
				result.push_back(type);
		return result;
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
		m_EntityByUUID.erase(m_Entities.at(entity.m_EntityID));
		m_Entities.erase(entity.m_EntityID);
		return true;
	}

	bool Scene::IsAlive(Entity entity) const noexcept
	{
		return entity.m_SceneID == m_SceneID && m_Entities.contains(entity.m_EntityID);
	}

	std::vector<Entity> Scene::GetEntities() const
	{
		std::vector<uint64_t> identities;
		identities.reserve(m_Entities.size());
		for (const auto& [identity, uuid] : m_Entities)
		{
			(void)uuid;
			identities.push_back(identity);
		}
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
