#include "Aster/Editor/ProjectDocument.h"
#include "Aster/Scene/Prefab.h"
#include <cmath>
#include <nlohmann/json.hpp>

namespace Aster
{
	std::vector<UUID> ProjectDocument::InstantiatePrefab(std::string_view asset, glm::vec3 offset)
	{
		if (!IsOpen() || m_Document.IsTransactionActive())
			throw std::logic_error("Prefab authoring requires an open project without an active gesture");
		for (int channel = 0; channel < 3; ++channel)
			if (!std::isfinite(offset[channel]))
				throw std::invalid_argument("Prefab offset must be finite");
		auto prefab = LoadPrefab(m_Root, asset);
		if (!prefab->GetEntityCount())
			return {};
		// Native instantiation prepares the combined component/global budgets on
		// a disposable copy. Only SceneDocument::Apply publishes the result.
		auto prepared = SceneSerializer::Deserialize(m_Document.Save());
		const auto created = Aster::InstantiatePrefab(*prepared, *prefab, offset);
		std::vector<UUID> ids;
		ids.reserve(created.size());
		for (auto entity : created)
			ids.push_back(prepared->GetUUID(entity));
		auto next = nlohmann::json::parse(SceneSerializer::Serialize(*prepared));
		// One array replacement also supports the full 1024-entity prefab budget
		// within the command model's 1000-operation limit.
		const auto commands = nlohmann::json{
			{"format", "aster.commands"},
			{"version", 1},
			{"patch", {{{"op", "replace"}, {"path", "/entities"}, {"value", std::move(next["entities"])}}}}};
		m_Document.Apply(commands.dump());
		return ids;
	}
}
