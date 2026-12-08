#pragma once
#include <filesystem>
#include <string_view>

namespace Aster
{
	void ValidateAssetPath(std::string_view path);
	// Existing files only. Canonical resolution rejects symlink escapes from root.
	std::filesystem::path ResolveAssetPath(const std::filesystem::path& root, std::string_view path);
}
