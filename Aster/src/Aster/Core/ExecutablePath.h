#pragma once
#include <filesystem>

namespace Aster
{
	// Native executable location, resolved through symlinks. Does not use argv[0]
	// or PATH. Throws if the operating system cannot provide a usable path.
	std::filesystem::path GetExecutablePath();
}
