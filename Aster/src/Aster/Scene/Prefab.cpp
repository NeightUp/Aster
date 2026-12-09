#include "Aster/Scene/Prefab.h"
#include "Aster/Assets/AssetPath.h"
#include "Aster/Audio/AudioSourceComponent.h"
#include "Aster/Physics/PhysicsComponents.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/DirectionalLightComponent.h"
#include "Aster/Scene/EnvironmentComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/RenderSettingsComponent.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/ScriptComponent.h"
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>

namespace Aster
{
	namespace
	{
		template <typename Component>
		void Copy(Scene& destination, Entity target, const Scene& source, Entity origin)
		{
			if (source.HasComponent<Component>(origin))
				destination.AddComponent<Component>(target, source.GetComponent<Component>(origin));
		}
	}
	std::unique_ptr<Scene> LoadPrefab(const std::filesystem::path& root, std::string_view asset)
	{
		auto path = ResolveAssetPath(root, asset);
		auto size = std::filesystem::file_size(path);
		if (size > SceneSerializer::MaxDocumentBytes)
			throw std::invalid_argument("Prefab exceeds document size limit");
		std::string text(static_cast<size_t>(size), '\0');
		std::ifstream input(path, std::ios::binary);
		if (!input.read(text.data(), static_cast<std::streamsize>(size)) ||
			input.peek() != std::char_traits<char>::eof())
			throw std::invalid_argument("Cannot read stable prefab asset");
		auto scene = SceneSerializer::Deserialize(text);
		if (scene->GetEntityCount() > MaxPrefabEntities)
			throw std::invalid_argument("Prefab exceeds 1024 entities");
		return scene;
	}
	std::vector<Entity> InstantiatePrefab(Scene& destination, const Scene& source, glm::vec3 offset)
	{
		for (int channel = 0; channel < 3; ++channel)
			if (!std::isfinite(offset[channel]))
				throw std::invalid_argument("Prefab offset must be finite");
		if (source.GetEntityCount() > MaxPrefabEntities)
			throw std::invalid_argument("Prefab exceeds 1024 entities");
		if (destination.GetEntityCount() > 100000 || source.GetEntityCount() > 100000 - destination.GetEntityCount())
			throw std::invalid_argument("Prefab would exceed scene entity limit");
		using Json = nlohmann::json;
		auto combined = Json::parse(SceneSerializer::Serialize(destination));
		auto prefab = Json::parse(SceneSerializer::Serialize(source));
		std::vector<UUID> ids;
		ids.reserve(source.GetEntityCount());
		std::set<UUID> unique;
		for (auto& entity : prefab["entities"])
		{
			UUID id;
			bool allocated = false;
			for (int attempt = 0; attempt < 128; ++attempt)
			{
				id = UUID::Generate();
				if (!destination.IsAlive(destination.FindEntity(id)) && !source.IsAlive(source.FindEntity(id)) &&
					unique.insert(id).second)
				{
					allocated = true;
					break;
				}
			}
			if (!allocated)
				throw std::runtime_error("Cannot allocate unique prefab UUID");
			entity["id"] = id.ToString();
			ids.push_back(id);
			auto& components = entity["components"];
			for (auto field = components.begin(); field != components.end(); ++field)
				if (field.key() != "Tag" && field.key() != "Transform" && field.key() != "Camera" &&
					field.key() != "MeshRenderer" && field.key() != "Environment" &&
					field.key() != "DirectionalLight" && field.key() != "RenderSettings" &&
					field.key() != "RigidBody" && field.key() != "Collider" && field.key() != "Script" &&
					field.key() != "AudioSource")
					throw std::invalid_argument("Prefab contains a component without a copy adapter");
			if (components.contains("Transform"))
			{
				for (int channel = 0; channel < 3; ++channel)
					components["Transform"]["position"][static_cast<size_t>(channel)] =
						components["Transform"]["position"][static_cast<size_t>(channel)].get<double>() +
						offset[channel];
			}
			else if (offset != glm::vec3(0))
				components["Transform"] = {
					{"position", {offset.x, offset.y, offset.z}}, {"rotation", {1, 0, 0, 0}}, {"scale", {1, 1, 1}}};
			combined["entities"].push_back(std::move(entity));
		}
		// The regular codec enforces global light/settings/environment/body/script
		// budgets as well as local transform and component constraints.
		auto prepared = SceneSerializer::Deserialize(combined.dump());
		std::vector<Entity> created;
		created.reserve(ids.size());
		try
		{
			for (auto id : ids)
			{
				auto origin = prepared->FindEntity(id);
				auto target = destination.CreateEntityWithUUID(id);
				created.push_back(target); // reserved above; no allocation after creation
				destination.RemoveComponent<TagComponent>(target);
				Copy<TagComponent>(destination, target, *prepared, origin);
				Copy<TransformComponent>(destination, target, *prepared, origin);
				Copy<CameraComponent>(destination, target, *prepared, origin);
				Copy<MeshRendererComponent>(destination, target, *prepared, origin);
				Copy<EnvironmentComponent>(destination, target, *prepared, origin);
				Copy<DirectionalLightComponent>(destination, target, *prepared, origin);
				Copy<RenderSettingsComponent>(destination, target, *prepared, origin);
				Copy<RigidBodyComponent>(destination, target, *prepared, origin);
				Copy<ColliderComponent>(destination, target, *prepared, origin);
				Copy<ScriptComponent>(destination, target, *prepared, origin);
				Copy<AudioSourceComponent>(destination, target, *prepared, origin);
			}
		}
		catch (...)
		{
			for (auto entity : created)
				destination.DestroyEntity(entity);
			throw;
		}
		return created;
	}
}
