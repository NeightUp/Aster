#pragma once
#include "Aster/Editor/SceneDocument.h"
#include <filesystem>
#include <string>
#include <string_view>

namespace Aster
{
	// Single-threaded project session. Opening is transactional. Saves detect
	// external changes before atomically replacing the scene file; not a file lock.
	class ProjectDocument
	{
	public:
		ProjectDocument() : m_SavedSnapshot(m_Document.Save())
		{
		}
		void Open(const std::filesystem::path& projectFile);
		// Requires an existing parent and a new directory. Never replaces existing
		// paths; rejected creation preserves this session. Explicitly opt in to
		// discarding unsaved authoring changes. Not a concurrent-writer file lock.
		void Create(const std::filesystem::path& directory, std::string_view name, bool discardChanges = false);
		void SaveScene();
		bool IsOpen() const
		{
			return !m_ProjectFile.empty();
		}
		bool IsModified() const;
		SceneDocument& GetDocument()
		{
			return m_Document;
		}
		const SceneDocument& GetDocument() const
		{
			return m_Document;
		}
		const std::string& GetName() const
		{
			return m_Name;
		}
		const std::filesystem::path& GetRoot() const
		{
			return m_Root;
		}
		const std::filesystem::path& GetProjectFile() const
		{
			return m_ProjectFile;
		}
		const std::string& GetScenePath() const
		{
			return m_ScenePath;
		}
		std::filesystem::path ResolveAsset(std::string_view path) const;

	private:
		SceneDocument m_Document;
		std::filesystem::path m_ProjectFile, m_Root, m_SceneFile;
		std::string m_Name, m_ScenePath, m_OriginalBytes, m_SavedSnapshot;
	};
}
