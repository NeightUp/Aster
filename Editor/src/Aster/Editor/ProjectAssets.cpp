#include "Aster/Editor/ProjectAssets.h"
#include "Aster/Assets/AssetPath.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/ProjectDocument.h"
#include <algorithm>
#include <nlohmann/json.hpp>

namespace Aster
{
	ProjectAssetListing ListProjectAssets(const ProjectDocument& project, std::string_view directory)
	{
		if (!project.IsOpen())
			throw std::logic_error("Open a project before browsing assets");
		const auto& root = project.GetRoot();
		if (std::filesystem::canonical(root) != root)
			throw std::runtime_error("Project root changed; reopen the project");
		auto folder = root;
		if (!directory.empty())
		{
			ValidateAssetPath(directory);
			for (const auto& segment : PathFromUTF8(directory))
			{
				folder /= segment;
				const auto status = std::filesystem::symlink_status(folder);
				if (!std::filesystem::is_directory(status))
					throw std::invalid_argument("Asset browser requires a project directory without symlinks");
			}
		}
		const auto resolved = std::filesystem::canonical(folder);
		const auto relative = resolved.lexically_relative(root);
		if (relative.empty() || relative.is_absolute() || *relative.begin() == "..")
			throw std::invalid_argument("Asset directory escaped the project root");
		ProjectAssetListing result;
		result.Directory = directory;
		size_t count = 0, bytes = 0;
		for (const auto& entry : std::filesystem::directory_iterator(resolved))
		{
			if (++count > 1024)
				throw std::length_error("Asset directory exceeds 1024 entries; organize files into subdirectories");
			const auto status = entry.symlink_status();
			if (!std::filesystem::is_directory(status) && !std::filesystem::is_regular_file(status))
			{
				++result.Skipped;
				continue;
			}
			auto path = PathToUTF8(entry.path().lexically_relative(root));
			try
			{
				ValidateAssetPath(path);
				// POSIX filenames may contain invalid UTF-8. Such names cannot be
				// referenced by portable scene JSON and must not corrupt agent output.
				(void)nlohmann::json(path).dump();
			}
			catch (const std::invalid_argument&)
			{
				++result.Skipped;
				continue;
			}
			catch (const nlohmann::json::type_error&)
			{
				++result.Skipped;
				continue;
			}
			bytes += path.size();
			if (bytes > 1024 * 1024)
				throw std::length_error("Asset directory paths exceed 1 MiB");
			const bool isDirectory = std::filesystem::is_directory(status);
			result.Entries.push_back({std::move(path), isDirectory, isDirectory ? 0 : entry.file_size()});
		}
		std::sort(
			result.Entries.begin(), result.Entries.end(), [](const auto& left, const auto& right)
			{ return left.Directory != right.Directory ? left.Directory > right.Directory : left.Path < right.Path; });
		return result;
	}
}
