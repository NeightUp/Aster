#include "Aster/Editor/RecentProjects.h"
#include "Aster/Core/JsonDocument.h"
#include "Aster/Core/Path.h"
#include "Aster/Core/UUID.h"
#include <algorithm>
#include <fstream>
#include <thread>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace Aster
{
	namespace
	{
		constexpr size_t s_MaxBytes = 128 * 1024;
		constexpr size_t s_MaxProjects = 12;
		bool SamePath(const std::filesystem::path& left, const std::filesystem::path& right)
		{
#ifdef _WIN32
			return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_EQUAL;
#else
			return left == right;
#endif
		}
		std::filesystem::path Normalize(const std::filesystem::path& path)
		{
			const auto text = PathToUTF8(path);
			if (text.empty() || text.size() > 4095 || text.find('\0') != std::string::npos)
				throw std::invalid_argument("Invalid recent project path");
			const auto normalized = std::filesystem::absolute(path).lexically_normal();
			if (PathToUTF8(normalized).size() > 4095)
				throw std::invalid_argument("Recent project path exceeds 4095 UTF-8 bytes");
			return normalized;
		}
		std::optional<std::string> Read(const std::filesystem::path& path)
		{
			std::error_code error;
			const auto status = std::filesystem::symlink_status(path, error);
			if (status.type() == std::filesystem::file_type::not_found)
				return {};
			if (error)
				throw std::filesystem::filesystem_error("Cannot inspect recent projects", path, error);
			if (!std::filesystem::is_regular_file(status))
				throw std::invalid_argument("Recent projects preferences must be a regular file");
			const auto size = std::filesystem::file_size(path);
			if (size > s_MaxBytes)
				throw std::invalid_argument("Recent projects preferences exceed 128 KiB");
			std::ifstream input(path, std::ios::binary);
			std::string text(static_cast<size_t>(size), '\0');
			if (!input || !input.read(text.data(), static_cast<std::streamsize>(size)) ||
				input.peek() != std::char_traits<char>::eof())
				throw std::runtime_error("Cannot read stable recent projects preferences");
			return text;
		}
	}

	RecentProjects::RecentProjects(const std::filesystem::path& file) : m_File(Normalize(file))
	{
	}

	void RecentProjects::Load()
	{
		if (m_Loaded)
			throw std::logic_error("Load recent projects preferences only once");
		auto original = Read(m_File);
		std::vector<std::filesystem::path> projects;
		if (original)
		{
			const auto document = Detail::ParseJsonDocument(*original, s_MaxBytes);
			if (!document.is_object() || document.size() != 3 ||
				document.value("format", "") != "aster.editor.recent" || !document.contains("version") ||
				!document["version"].is_number_integer() || document["version"] != 1 ||
				!document.contains("projects") || !document["projects"].is_array() ||
				document["projects"].size() > s_MaxProjects)
				throw std::invalid_argument("Unsupported recent projects preferences");
			for (const auto& value : document["projects"])
			{
				if (!value.is_string())
					throw std::invalid_argument("Invalid recent project entry");
				const auto path = PathFromUTF8(value.get_ref<const std::string&>());
				if (!path.is_absolute())
					throw std::invalid_argument("Recent project paths must be absolute");
				const auto normalized = Normalize(path);
				if (std::any_of(projects.begin(), projects.end(),
								[&](const auto& entry) { return SamePath(entry, normalized); }))
					throw std::invalid_argument("Duplicate recent project entry");
				projects.push_back(normalized);
			}
		}
		m_Projects = std::move(projects);
		m_Original = std::move(original);
		m_Loaded = true;
	}

	void RecentProjects::Remember(const std::filesystem::path& project)
	{
		const auto path = Normalize(project);
		std::error_code error;
		if (!std::filesystem::is_regular_file(path, error) || error)
			throw std::invalid_argument("Only an existing project file can be remembered");
		auto projects = m_Projects;
		std::erase_if(projects, [&](const auto& entry) { return SamePath(entry, path); });
		projects.insert(projects.begin(), path);
		if (projects.size() > s_MaxProjects)
			projects.resize(s_MaxProjects);
		m_Projects = std::move(projects);
	}

	void RecentProjects::Remove(const std::filesystem::path& project)
	{
		const auto path = Normalize(project);
		std::erase_if(m_Projects, [&](const auto& entry) { return SamePath(entry, path); });
	}

	void RecentProjects::Save()
	{
		if (!m_Loaded)
			throw std::logic_error("Load recent projects before saving preferences");
		auto entries = nlohmann::json::array();
		for (const auto& path : m_Projects)
			entries.push_back(PathToUTF8(path));
		auto text = nlohmann::json{{"format", "aster.editor.recent"}, {"version", 1}, {"projects", entries}}.dump();
		if (text.size() > s_MaxBytes)
			throw std::invalid_argument("Serialized recent projects preferences exceed 128 KiB");
		const auto validate = [&]
		{
			if (Read(m_File) != m_Original)
				throw std::runtime_error("Recent projects changed externally; restart before saving preferences");
		};
		validate();
		if (m_Original && text == *m_Original)
			return;
		const auto directory = m_File.parent_path() / (".aster-recent-" + UUID::Generate().ToString());
		const auto temporary = directory / "recent.tmp";
		struct Cleanup
		{
			std::filesystem::path Directory, File;
			bool Owned = false;
			~Cleanup()
			{
				if (Owned)
				{
					try
					{
						std::error_code ignored;
						std::filesystem::remove(File, ignored);
						std::filesystem::remove(Directory, ignored);
					}
					catch (...)
					{
					}
				}
			}
		} cleanup{directory, temporary};
		if (!std::filesystem::create_directory(directory))
			throw std::runtime_error("Cannot reserve preferences save directory");
		cleanup.Owned = true;
		std::ofstream output(temporary, std::ios::binary);
		output.write(text.data(), static_cast<std::streamsize>(text.size()));
		output.close();
		if (!output)
			throw std::runtime_error("Cannot write recent projects preferences");
#ifdef _WIN32
		for (unsigned attempt = 0;; ++attempt)
		{
			validate();
			if (m_Original ? ReplaceFileW(m_File.c_str(), temporary.c_str(), nullptr, 0, nullptr, nullptr) != FALSE
						   : MoveFileW(temporary.c_str(), m_File.c_str()) != FALSE)
				break;
			const auto error = GetLastError();
			if (attempt == 7 || (error != ERROR_SHARING_VIOLATION && error != ERROR_UNABLE_TO_REMOVE_REPLACED))
				throw std::system_error(static_cast<int>(error), std::system_category(),
										"Cannot publish recent projects preferences");
			std::this_thread::sleep_for(std::chrono::milliseconds(std::min(10u << attempt, 100u)));
		}
#else
		std::filesystem::permissions(temporary,
									 std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
		validate();
		if (m_Original)
			std::filesystem::rename(temporary, m_File);
		else
			std::filesystem::create_hard_link(temporary, m_File);
#endif
		m_Original = std::move(text);
	}
}
