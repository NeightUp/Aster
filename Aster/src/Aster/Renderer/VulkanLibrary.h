#pragma once
#include <cstdint>
#include <string>

namespace Aster
{
	// Bundled macOS library (confined for application layouts), otherwise an empty
	// name asks Vulkan-Hpp to use the platform loader search. Windows graphics executables must have a
	// pathname shorter than 260 UTF-16 code units (separate from asset file I/O).
	// No library is loaded here. GLFW/NVRHI use the same entry-point provider.
	std::string GetVulkanLibraryPath();
	// Loads the provider and queries its global API version, without a window,
	// instance, device or GPU validation. Throws on missing/failed entry points.
	uint32_t GetVulkanLoaderVersion();
}
