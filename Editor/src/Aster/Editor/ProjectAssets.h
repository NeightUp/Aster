#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace Aster
{
	class ProjectDocument;
	struct ProjectAssetEntry
	{
		std::string Path;
		bool Directory = false;
		uintmax_t Bytes = 0;
	};
	struct ProjectAssetListing
	{
		std::string Directory;
		std::vector<ProjectAssetEntry> Entries;
		size_t Skipped = 0;
	};
	// Owner-thread, read-only directory snapshot. Empty directory means project root.
	// Does not follow symlinks. Rejects traversal and oversized directories rather
	// than returning partial results. Filesystem changes may invalidate the snapshot;
	// consumers must resolve/validate paths again when loading or exporting assets.
	ProjectAssetListing ListProjectAssets(const ProjectDocument& project, std::string_view directory = {});
}
