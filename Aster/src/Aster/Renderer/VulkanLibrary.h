#pragma once
#include <cstdint>
#include <string>

namespace Aster
{
	// Absolute adjacent library on macOS when bundled, otherwise an empty name
	// asks Vulkan-Hpp to use the normal platform loader search. No library is loaded
	// here. GLFW and NVRHI must use the same entry-point provider.
	std::string GetVulkanLibraryPath();
	// Loads the provider and queries its global API version, without a window,
	// instance, device or GPU validation. Throws on missing/failed entry points.
	uint32_t GetVulkanLoaderVersion();
}
