#pragma once
#include "Aster/Assets/ModelAsset.h"
#include "Aster/Scene/Scene.h"
#include <map>
#include <memory>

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

	// Main-thread immutable model cache, bounded to 16 assets / 256 MiB of retained
	// payload. A project/root change requires a new cache. Reload is explicit.
	class SceneAssets
	{
	public:
		explicit SceneAssets(const std::filesystem::path& root);
		std::shared_ptr<const ModelAsset> GetModel(std::string_view path);
		std::vector<SceneMesh> Prepare(const Scene& scene);
		size_t GetAssetCount() const
		{
			return m_Models.size();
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
		std::filesystem::path m_Root;
		std::map<std::filesystem::path, Entry> m_Models;
		size_t m_PayloadBytes = 0;
	};
}
