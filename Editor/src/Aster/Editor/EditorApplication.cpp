#include "Aster/Editor/EditorApplication.h"
#include "Aster/Editor/EditorBranding.h"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <system_error>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace Aster
{
#ifdef _WIN32
	namespace
	{
		bool IsRedirected(HANDLE handle)
		{
			if (!handle || handle == INVALID_HANDLE_VALUE)
				return false;
			const auto type = GetFileType(handle);
			if (type == FILE_TYPE_PIPE || type == FILE_TYPE_DISK)
				return true;
			DWORD mode = 0;
			// NUL is a valid character device, but is not a console. Explicit
			// suppression must not be replaced by a console or a modal error.
			return type == FILE_TYPE_CHAR && !GetConsoleMode(handle, &mode);
		}
	}
#endif
	EditorConsole::~EditorConsole()
	{
#ifdef _WIN32
		if (m_Attached)
		{
			try
			{
				std::cout.flush();
				std::cerr.flush();
			}
			catch (...)
			{ /* Destruction must not throw, including during error reporting. */
			}
			std::fflush(stdout);
			std::fflush(stderr);
			// The process owns its console association. CRT exit/late DLL startup
			// can still inspect standard handles after this local guard is gone;
			// early FreeConsole invalidates them. Windows detaches at process exit.
		}
#endif
	}
	void EditorConsole::Open(bool requested)
	{
#ifdef _WIN32
		if (!requested || m_Attached)
			return;
		const std::array<DWORD, 3> identifiers{STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE};
		std::array<HANDLE, 3> original{};
		std::array<bool, 3> redirected{};
		for (size_t index = 0; index < original.size(); ++index)
		{
			original[index] = GetStdHandle(identifiers[index]);
			redirected[index] = IsRedirected(original[index]);
		}
		// Fully redirected diagnostics already have a destination; no empty console.
		if (redirected[1] && redirected[2])
			return;
		if (GetConsoleCP() == 0)
		{
			if (!AttachConsole(ATTACH_PARENT_PROCESS) && !AllocConsole())
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
										"Cannot open editor console");
			m_Attached = true;
		}
		for (size_t index = 0; index < original.size(); ++index)
		{
			if (redirected[index])
			{
				if (!SetStdHandle(identifiers[index], original[index]))
					throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
											"Cannot retain redirected editor stream");
				continue;
			}
			FILE* stream = index == 0 ? stdin : index == 1 ? stdout : stderr;
			const auto* name = index == 0 ? L"CONIN$" : L"CONOUT$";
			const auto* mode = index == 0 ? L"r" : L"w";
#ifdef _MSC_VER
			FILE* reopened = nullptr;
			if (_wfreopen_s(&reopened, name, mode, stream) != 0 || !reopened)
#else
			if (!_wfreopen(name, mode, stream))
#endif
				throw std::runtime_error("Cannot bind editor console stream");
		}
		std::cin.clear();
		std::cout.clear();
		std::cerr.clear();
#else
		(void)requested;
#endif
	}
	void ApplyEditorApplicationIcon(GLFWwindow* window)
	{
		if (!window)
			throw std::invalid_argument("Editor icon requires a window");
#ifdef _WIN32
		const auto icon = GetEditorIcon();
		std::vector<unsigned char> pixels(icon.Pixels.begin(), icon.Pixels.end());
		const GLFWimage image{icon.Size, icon.Size, pixels.data()};
		glfwSetWindowIcon(window, 1, &image);
		if (glfwGetError(nullptr) != GLFW_NO_ERROR)
			throw std::runtime_error("Cannot set editor application icon");
#endif
	}
	void ReportEditorError(std::string_view message) noexcept
	{
#ifdef _WIN32
		if (GetConsoleCP() != 0)
			return;
		for (const auto identifier : {STD_OUTPUT_HANDLE, STD_ERROR_HANDLE})
		{
			if (IsRedirected(GetStdHandle(identifier)))
				return;
		}
		std::array<wchar_t, 8193> text{};
		const auto count = static_cast<int>(std::min(message.size(), size_t(8192)));
		if (count > 0 && MultiByteToWideChar(CP_UTF8, 0, message.data(), count, text.data(), 8192) > 0)
			MessageBoxW(nullptr, text.data(), L"Aster Editor error", MB_OK | MB_ICONERROR | MB_TASKMODAL);
		else
			MessageBoxW(nullptr, L"Aster Editor failed. Run with --console or redirect stderr for diagnostics.",
						L"Aster Editor error", MB_OK | MB_ICONERROR | MB_TASKMODAL);
#else
		(void)message;
#endif
	}
}
