#pragma once
#include "Aster/Assets/EnvironmentMap.h"
#include "Aster/Assets/ModelAsset.h"
#include "Aster/Scene/Scene.h"
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace Aster
{
	struct SceneMesh
	{
		UUID EntityID;
		std::shared_ptr<const ModelAsset> Model;
		size_t MeshIndex = 0;
		glm::mat4 World{1};
		glm::vec3 Minimum{0}, Maximum{0};
	};
	struct SceneEnvironment
	{
		std::shared_ptr<const EnvironmentMap> Map;
		float Intensity = 1, RotationRadians = 0;
	};

	// Main-thread immutable model/environment cache, bounded to 16 assets / 256 MiB of retained
	// payload. A project/root change requires a new cache. Reload is explicit.
	class SceneAssets
	{
	public:
		explicit SceneAssets(const std::filesystem::path& root);
		std::shared_ptr<const ModelAsset> GetModel(std::string_view path);
		std::shared_ptr<const EnvironmentMap> GetEnvironment(std::string_view path);
		std::optional<SceneEnvironment> PrepareEnvironment(const Scene& scene);
		std::vector<SceneMesh> Prepare(const Scene& scene);
		size_t GetAssetCount() const
		{
			return m_Models.size() + m_Environments.size();
		}
		size_t GetPayloadBytes() const
		{
			return m_PayloadBytes;
		}

	private:
		struct Entry
		{
			std::shared_ptr<const ModelAsset> Model;
			std::vector<std::pair<glm::vec3, glm::vec3>> Bounds;
		};
		const Entry& GetModelEntry(std::string_view path);
		std::filesystem::path m_Root;
		std::map<std::filesystem::path, Entry> m_Models;
		std::map<std::filesystem::path, std::shared_ptr<const EnvironmentMap>> m_Environments;
		size_t m_PayloadBytes = 0;
	};
}
