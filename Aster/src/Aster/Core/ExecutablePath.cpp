#include "Aster/Core/ExecutablePath.h"
#include <stdexcept>
#include <system_error>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace Aster
{
	std::filesystem::path GetExecutablePath()
	{
#ifdef _WIN32
		for (size_t capacity = 512; capacity <= 32768; capacity *= 2)
		{
			std::vector<wchar_t> buffer(capacity);
			const auto count = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
			if (!count)
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
										"Cannot locate executable");
			if (count < buffer.size())
				return std::filesystem::canonical(std::filesystem::path(std::wstring(buffer.data(), count)));
		}
		throw std::runtime_error("Executable path exceeds Windows path limit");
#elif defined(__APPLE__)
		uint32_t size = 512;
		std::vector<char> buffer(size);
		if (_NSGetExecutablePath(buffer.data(), &size) != 0)
		{
			if (size > 1024 * 1024)
				throw std::runtime_error("Executable path exceeds size limit");
			buffer.resize(size);
			if (_NSGetExecutablePath(buffer.data(), &size) != 0)
				throw std::runtime_error("Cannot locate executable");
		}
		return std::filesystem::canonical(std::filesystem::path(buffer.data()));
#elif defined(__linux__)
		return std::filesystem::canonical(std::filesystem::read_symlink("/proc/self/exe"));
#else
		throw std::runtime_error("Executable path lookup is unsupported on this platform");
#endif
	}
}
