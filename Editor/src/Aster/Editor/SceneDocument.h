#pragma once

#include "Aster/Scene/SceneSerializer.h"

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
		void Load(std::string_view document);
		bool Apply(std::string_view commands);
		bool Undo();
		bool Redo();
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
		std::vector<std::string> m_Undo;
		std::vector<std::string> m_Redo;
	};

}
