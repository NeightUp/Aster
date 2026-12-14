#pragma once
#include <filesystem>
#include <optional>
struct GLFWwindow;

namespace Aster
{
	// Synchronous editor-thread dialogs. The parent GLFW window must be live.
	// Cancellation returns nullopt; initialization/platform failures throw. No
	// project data is loaded or changed here; callers retain unsaved-change checks.
	std::optional<std::filesystem::path> PickProjectFile(GLFWwindow* parent, const std::filesystem::path& initial = {});
	std::optional<std::filesystem::path> PickProjectDirectory(GLFWwindow* parent,
															  const std::filesystem::path& initial = {});
}
