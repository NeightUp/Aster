#pragma once
#include "Aster/Scene/Scene.h"
#include <filesystem>
#include <glm/glm.hpp>
#include <string_view>

namespace Aster
{
	inline constexpr size_t MaxPrefabEntities = 1024;
	// Prefabs use the scene schema, with at most 1024 entities. Asset references
	// are relative to the destination project root, not the prefab's directory.
	std::unique_ptr<Scene> LoadPrefab(const std::filesystem::path& root, std::string_view asset);
	// Validates the combined scene before adding anything; failures roll back new
	// entities. Existing handles/references remain valid. UUIDs are always fresh.
	std::vector<Entity> InstantiatePrefab(Scene& destination, const Scene& source, glm::vec3 offset = glm::vec3(0));
}
