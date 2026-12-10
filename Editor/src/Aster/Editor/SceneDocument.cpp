#include "Aster/Editor/SceneDocument.h"
#include "Aster/Core/JsonDocument.h"

#include <algorithm>
#include <numeric>

namespace Aster
{

	SceneDocument::SceneDocument()
		: m_Scene(std::make_unique<Scene>()), m_Snapshot(SceneSerializer::Serialize(*m_Scene))
	{
	}
	std::string SceneDocument::Save() const
	{
		return m_Snapshot;
	}

	void SceneDocument::Load(std::string_view document)
	{
		if (IsTransactionActive())
			throw std::logic_error("Finish the active scene transaction before loading");
		auto next = SceneSerializer::Deserialize(document);
		auto snapshot = SceneSerializer::Serialize(*next);
		const auto revision = UUID::Generate();
		m_Scene = std::move(next);
		m_Snapshot = std::move(snapshot);
		m_Revision = revision;
		m_Undo.clear();
		m_Redo.clear();
	}

	bool SceneDocument::Apply(std::string_view commands)
	{
		using Json = nlohmann::json;
		try
		{
			auto packet = Detail::ParseJsonDocument(commands, SceneSerializer::MaxDocumentBytes);
			if (!packet.is_object() || packet.size() != 3 || packet.value("format", "") != "aster.commands" ||
				!packet.contains("version") || !packet["version"].is_number_integer() || packet["version"] != 1 ||
				!packet.contains("patch") || !packet["patch"].is_array() || packet["patch"].size() > 1000)
				throw std::invalid_argument(
					"Expected a version-1 aster.commands packet with at most 1000 JSON Patch operations");
			auto previous = Save();
			auto patched = Json::parse(previous).patch(packet.at("patch"));
			auto next = SceneSerializer::Deserialize(patched.dump());
			auto snapshot = SceneSerializer::Serialize(*next);
			if (snapshot == previous)
				return false;
			const auto revision = UUID::Generate();
			if (!IsTransactionActive())
			{
				m_Undo.push_back(std::move(previous));
				m_Redo.clear();
			}
			m_Scene = std::move(next);
			m_Snapshot = std::move(snapshot);
			m_Revision = revision;
			TrimHistory();
			return true;
		}
		catch (const Json::exception& error)
		{
			throw std::invalid_argument(std::string("Invalid scene command: ") + error.what());
		}
	}

	UUID SceneDocument::DuplicateEntity(UUID source)
	{
		if (IsTransactionActive())
			throw std::logic_error("Finish the active scene transaction before duplicating");
		if (!m_Scene->IsAlive(m_Scene->FindEntity(source)))
			throw std::invalid_argument("Cannot duplicate an entity outside the document");
		if (m_Scene->GetEntityCount() >= SceneSerializer::MaxEntities)
			throw std::invalid_argument("Duplicate would exceed scene entity limit");
		auto snapshot = nlohmann::json::parse(m_Snapshot);
		const auto sourceID = source.ToString();
		const auto& entities = snapshot.at("entities");
		const auto record = std::find_if(entities.begin(), entities.end(),
										 [&](const auto& entity) { return entity.at("id") == sourceID; });
		if (record == entities.end())
			throw std::logic_error("Serialized source entity is missing");
		auto copy = *record;
		for (int attempt = 0; attempt < 128; ++attempt)
		{
			const auto id = UUID::Generate();
			if (m_Scene->IsAlive(m_Scene->FindEntity(id)))
				continue;
			copy["id"] = id.ToString();
			Apply(nlohmann::json{{"format", "aster.commands"},
								 {"version", 1},
								 {"patch", {{{"op", "add"}, {"path", "/entities/-"}, {"value", std::move(copy)}}}}}
					  .dump());
			return id;
		}
		throw std::runtime_error("Cannot allocate a unique duplicate UUID");
	}

	bool SceneDocument::Undo()
	{
		if (IsTransactionActive())
			throw std::logic_error("Finish the active scene transaction before undo");
		if (!CanUndo())
			return false;
		auto next = SceneSerializer::Deserialize(m_Undo.back());
		const auto revision = UUID::Generate();
		m_Redo.push_back(Save());
		m_Snapshot = std::move(m_Undo.back());
		m_Undo.pop_back();
		m_Scene = std::move(next);
		m_Revision = revision;
		TrimHistory();
		return true;
	}

	bool SceneDocument::Redo()
	{
		if (IsTransactionActive())
			throw std::logic_error("Finish the active scene transaction before redo");
		if (!CanRedo())
			return false;
		auto next = SceneSerializer::Deserialize(m_Redo.back());
		const auto revision = UUID::Generate();
		m_Undo.push_back(Save());
		m_Snapshot = std::move(m_Redo.back());
		m_Redo.pop_back();
		m_Scene = std::move(next);
		m_Revision = revision;
		TrimHistory();
		return true;
	}

	void SceneDocument::BeginTransaction()
	{
		if (IsTransactionActive())
			throw std::logic_error("A scene transaction is already active");
		m_TransactionStart = Save();
	}

	bool SceneDocument::CommitTransaction()
	{
		if (!IsTransactionActive())
			return false;
		const bool changed = m_Snapshot != *m_TransactionStart;
		if (changed)
		{
			m_Undo.push_back(*m_TransactionStart);
			m_Redo.clear();
		}
		m_TransactionStart.reset();
		TrimHistory();
		return changed;
	}

	bool SceneDocument::CancelTransaction()
	{
		if (!IsTransactionActive())
			return false;
		auto restored = SceneSerializer::Deserialize(*m_TransactionStart);
		const auto revision = UUID::Generate();
		m_Scene = std::move(restored);
		m_Snapshot = std::move(*m_TransactionStart);
		m_Revision = revision;
		m_TransactionStart.reset();
		return true;
	}

	void SceneDocument::TrimHistory()
	{
		constexpr size_t MaxBytes = 64 * 1024 * 1024;
		auto bytes = [](const auto& history)
		{
			return std::accumulate(history.begin(), history.end(), size_t{0},
								   [](size_t sum, const auto& snapshot) { return sum + snapshot.size(); });
		};
		while (m_Undo.size() > 64 || m_Redo.size() > 64 || bytes(m_Undo) + bytes(m_Redo) > MaxBytes)
		{
			if (!m_Undo.empty())
				m_Undo.erase(m_Undo.begin());
			else
				m_Redo.erase(m_Redo.begin());
		}
	}

}
