#include "Aster/Editor/NativeProjectDialogs.h"
#include "Aster/Core/Path.h"
#include <memory>
#include <stdexcept>
#define GLFW_INCLUDE_NONE
#ifdef _WIN32
#define NOMINMAX
#define GLFW_EXPOSE_NATIVE_WIN32
#elif defined(__APPLE__)
#define GLFW_EXPOSE_NATIVE_COCOA
#else
#define GLFW_EXPOSE_NATIVE_X11
#include <gtk/gtk.h>
#endif
#include <nfd_glfw3.h>

namespace Aster
{
	namespace
	{
		std::runtime_error DialogError()
		{
			const char* error = NFD_GetError();
			return std::runtime_error(std::string("Native project dialog: ") + (error ? error : "unknown error"));
		}
		struct DialogSession
		{
			explicit DialogSession(GLFWwindow* parent)
			{
				if (!parent)
					throw std::invalid_argument("Native project dialog requires a parent window");
#if !defined(_WIN32) && !defined(__APPLE__)
				// GTK must not change the engine's numeric locale during a file picker.
				static const bool s_LocaleConfigured = []
				{
					gtk_disable_setlocale();
					return true;
				}();
				(void)s_LocaleConfigured;
#endif
				if (NFD_Init() != NFD_OKAY)
					throw DialogError();
			}
			~DialogSession()
			{
				NFD_Quit();
			}
			DialogSession(const DialogSession&) = delete;
			DialogSession& operator=(const DialogSession&) = delete;
		};
		std::optional<std::filesystem::path> Pick(GLFWwindow* parent, const std::filesystem::path& initial,
												  bool directory)
		{
			const auto initialText = PathToUTF8(initial);
			if (initialText.find('\0') != std::string::npos)
				throw std::invalid_argument("Invalid native dialog directory");
			DialogSession session(parent);
			nfdwindowhandle_t handle{};
			NFD_GetNativeWindowFromGLFWWindow(parent, &handle);
			nfdu8char_t* raw = nullptr;
			nfdresult_t result;
			if (directory)
			{
				nfdpickfolderu8args_t args{};
				args.defaultPath = initialText.empty() ? nullptr : initialText.c_str();
				args.parentWindow = handle;
				result = NFD_PickFolderU8_With(&raw, &args);
			}
			else
			{
				const nfdu8filteritem_t filter{"Aster projects", "asterproject"};
				nfdopendialogu8args_t args{};
				args.filterList = &filter;
				args.filterCount = 1;
				args.defaultPath = initialText.empty() ? nullptr : initialText.c_str();
				args.parentWindow = handle;
				result = NFD_OpenDialogU8_With(&raw, &args);
			}
			std::unique_ptr<nfdu8char_t, decltype(&NFD_FreePathU8)> path(raw, NFD_FreePathU8);
			if (result == NFD_CANCEL)
				return {};
			if (result != NFD_OKAY || !path)
				throw DialogError();
			return PathFromUTF8(path.get());
		}
	}
	std::optional<std::filesystem::path> PickProjectFile(GLFWwindow* parent, const std::filesystem::path& initial)
	{
		return Pick(parent, initial, false);
	}
	std::optional<std::filesystem::path> PickProjectDirectory(GLFWwindow* parent, const std::filesystem::path& initial)
	{
		return Pick(parent, initial, true);
	}
}
