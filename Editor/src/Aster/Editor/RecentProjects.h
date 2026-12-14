#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace Aster
{
	// Main-thread editor preference model, independent of scene history and ImGui.
	// Load once before Save. Atomic publication detects external edits; it is not
	// a concurrent-writer lock. Remember is also usable without disk persistence.
	class RecentProjects
	{
	public:
		explicit RecentProjects(const std::filesystem::path& file);
		void Load();
		void Save();
		void Remember(const std::filesystem::path& project);
		void Remove(const std::filesystem::path& project);
		const std::vector<std::filesystem::path>& GetProjects() const
		{
			return m_Projects;
		}

	private:
		std::filesystem::path m_File;
		std::vector<std::filesystem::path> m_Projects;
		std::optional<std::string> m_Original;
		bool m_Loaded = false;
	};
}
