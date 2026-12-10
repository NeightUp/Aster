#include "Aster/Renderer/VulkanLibrary.h"
#include "Aster/Assets/AssetPath.h"
#include "Aster/Core/ExecutablePath.h"
#include "Aster/Runtime/RuntimeLayout.h"
#include <stdexcept>
#include <vulkan/vulkan.hpp>

namespace Aster
{
	std::string GetVulkanLibraryPath()
	{
#ifdef __APPLE__
		const auto layout = ResolveRuntimeLayout(GetExecutablePath());
		if (layout.ApplicationBundle)
			return ResolveAssetPath(layout.NativeLibraryRoot, "libMoltenVK.dylib").string();
		const auto path = layout.NativeLibraryRoot / "libMoltenVK.dylib";
		if (std::filesystem::exists(path))
		{
			if (!std::filesystem::is_regular_file(path))
				throw std::runtime_error("Bundled Vulkan library is not a regular file");
			return std::filesystem::canonical(path).string();
		}
#endif
		return {};
	}
	uint32_t GetVulkanLoaderVersion()
	{
		vk::detail::DynamicLoader library(GetVulkanLibraryPath());
		const auto getProc = library.getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
		if (!getProc)
			throw std::runtime_error("Vulkan loader entry point is unavailable");
		const auto enumerate =
			reinterpret_cast<PFN_vkEnumerateInstanceVersion>(getProc(nullptr, "vkEnumerateInstanceVersion"));
		uint32_t version = 0;
		if (!enumerate || enumerate(&version) != VK_SUCCESS)
			throw std::runtime_error("Vulkan loader API version is unavailable");
		return version;
	}
}
