#pragma once
#include <filesystem>
#include <string_view>

namespace Aster
{
	// Portable relative UTF-8 text, at most 4096 bytes. Rejects malformed Unicode,
	// control bytes, reserved names and unsafe segments without filesystem I/O.
	void ValidateAssetPath(std::string_view path);
	// Existing files only. Canonical resolution rejects symlink escapes from root.
	std::filesystem::path ResolveAssetPath(const std::filesystem::path& root, std::string_view path);
}
