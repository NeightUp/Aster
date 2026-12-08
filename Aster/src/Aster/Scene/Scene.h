#pragma once

#include "Aster/Core/UUID.h"
#include "Aster/Scene/Components.h"
#include "Aster/Scene/Entity.h"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <typeindex>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace Aster
{

	template <typename T>
	concept SceneComponent =
		std::is_object_v<T> && !std::is_const_v<T> && !std::is_volatile_v<T> && std::is_nothrow_destructible_v<T>;

	// Single-threaded scene ownership. Component references remain stable until that
	// component is removed or its entity/scene is destroyed. Snapshots are sorted.
	class Scene
	{
	public:
		Scene();
		Scene(const Scene&) = delete;
		Scene& operator=(const Scene&) = delete;
		Scene(Scene&&) = delete;
		Scene& operator=(Scene&&) = delete;

		Entity CreateEntity(std::string name = "Entity");
		Entity CreateEntityWithUUID(UUID id, std::string name = "Entity");
		UUID GetUUID(Entity entity) const;
		Entity FindEntity(UUID id) const;
		std::vector<std::type_index> GetComponentTypes(Entity entity) const;
		bool DestroyEntity(Entity entity);
		bool IsAlive(Entity entity) const noexcept;
		size_t GetEntityCount() const noexcept
		{
			return m_Entities.size();
		}
		std::vector<Entity> GetEntities() const;

		template <SceneComponent T, typename... Args>
		T& AddComponent(Entity entity, Args&&... args)
		{
			RequireAlive(entity);
			auto* storage = FindStorage<T>();
			if (storage && storage->Values.contains(entity.m_EntityID))
				throw std::logic_error("Entity already has this component");

			// Construct before changing storage so throwing constructors leave no component.
			auto component = std::make_unique<T>(std::forward<Args>(args)...);
			if (!storage)
			{
				auto newStorage = std::make_unique<ComponentStorage<T>>();
				storage = newStorage.get();
				m_Storages.emplace(std::type_index(typeid(T)), std::move(newStorage));
			}
			auto [position, inserted] = storage->Values.emplace(entity.m_EntityID, std::move(component));
			(void)inserted;
			return *position->second;
		}

		template <SceneComponent T>
		bool HasComponent(Entity entity) const
		{
			if (!IsAlive(entity))
				return false;
			const auto* storage = FindStorage<T>();
			return storage && storage->Values.contains(entity.m_EntityID);
		}

		template <SceneComponent T>
		T& GetComponent(Entity entity)
		{
			RequireAlive(entity);
			auto* storage = FindStorage<T>();
			if (!storage || !storage->Values.contains(entity.m_EntityID))
				throw std::out_of_range("Entity does not have this component");
			return *storage->Values.at(entity.m_EntityID);
		}

		template <SceneComponent T>
		const T& GetComponent(Entity entity) const
		{
			RequireAlive(entity);
			const auto* storage = FindStorage<T>();
			if (!storage || !storage->Values.contains(entity.m_EntityID))
				throw std::out_of_range("Entity does not have this component");
			return *storage->Values.at(entity.m_EntityID);
		}

		template <SceneComponent T>
		bool RemoveComponent(Entity entity)
		{
			RequireAlive(entity);
			auto* storage = FindStorage<T>();
			return storage && storage->Values.erase(entity.m_EntityID) != 0;
		}

	private:
		struct Storage
		{
			virtual ~Storage() = default;
			virtual void Erase(uint64_t entityID) = 0;
			virtual bool Contains(uint64_t entityID) const = 0;
		};

		template <SceneComponent T>
		struct ComponentStorage final : Storage
		{
			std::unordered_map<uint64_t, std::unique_ptr<T>> Values;
			bool Contains(uint64_t entityID) const override
			{
				return Values.contains(entityID);
			}
			void Erase(uint64_t entityID) override
			{
				Values.erase(entityID);
			}
		};

		template <SceneComponent T>
		ComponentStorage<T>* FindStorage()
		{
			auto position = m_Storages.find(std::type_index(typeid(T)));
			return position == m_Storages.end() ? nullptr : static_cast<ComponentStorage<T>*>(position->second.get());
		}

		template <SceneComponent T>
		const ComponentStorage<T>* FindStorage() const
		{
			auto position = m_Storages.find(std::type_index(typeid(T)));
			return position == m_Storages.end() ? nullptr
												: static_cast<const ComponentStorage<T>*>(position->second.get());
		}

		void RequireAlive(Entity entity) const;

		uint64_t m_SceneID;
		uint64_t m_NextEntityID = 1;
		std::unordered_map<uint64_t, UUID> m_Entities;
		std::map<UUID, uint64_t> m_EntityByUUID;
		std::unordered_map<std::type_index, std::unique_ptr<Storage>> m_Storages;
	};

} // namespace Aster
