#pragma once

#include "Aster/Scene/SceneSerializer.h"

#include <optional>
#include <vector>

namespace Aster
{

	// Shared editor model for the GUI and agent tooling. Changes are validated transactions.
	class SceneDocument
	{
	public:
		SceneDocument();
		const Scene& GetScene() const
		{
			return *m_Scene;
		}
		std::string Save() const;
		// Borrowed canonical text, without serializing/copying on reads. Expires
		// on document mutation, move or destruction. All access is owner-thread only.
		std::string_view GetSnapshot() const
		{
			return m_Snapshot;
		}
		UUID GetRevision() const
		{
			return m_Revision;
		}
		void Load(std::string_view document);
		bool Apply(std::string_view commands);
		// Append a serialized copy with a fresh UUID as one history entry. Requires
		// an existing UUID and no active gesture. Validates combined scene budgets;
		// rejection preserves document/history/revision. Success replaces handles.
		UUID DuplicateEntity(UUID source);
		bool Undo();
		bool Redo();
		// Validated Apply calls inside a gesture update the preview but create one
		// history entry on commit. Cancel restores the baseline and preserves redo.
		void BeginTransaction();
		bool CommitTransaction();
		bool CancelTransaction();
		bool IsTransactionActive() const
		{
			return m_TransactionStart.has_value();
		}
		bool CanUndo() const
		{
			return !m_Undo.empty();
		}
		bool CanRedo() const
		{
			return !m_Redo.empty();
		}

	private:
		void TrimHistory();
		std::unique_ptr<Scene> m_Scene;
		std::string m_Snapshot;
		std::vector<std::string> m_Undo;
		std::vector<std::string> m_Redo;
		std::optional<std::string> m_TransactionStart;
		UUID m_Revision = UUID::Generate();
	};

}
