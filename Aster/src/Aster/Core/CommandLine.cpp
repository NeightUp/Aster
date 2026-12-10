#include "Aster/Core/CommandLine.h"

#include <memory>
#include <stdexcept>
#include <system_error>
#include <utility>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>

#include <shellapi.h>
#endif

namespace Aster
{

	std::vector<std::string> GetApplicationArguments(int argc, char** argv)
	{
		std::vector<std::string> result;
#ifdef _WIN32
		(void)argc;
		(void)argv;
		int count = 0;
		const auto commandLine = GetCommandLineW();
		if (!commandLine)
			throw std::runtime_error("Cannot read the native application command line");
		auto arguments = CommandLineToArgvW(commandLine, &count);
		if (!arguments)
			throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
									"Cannot read Unicode application arguments");
		const std::unique_ptr<wchar_t*, decltype(&LocalFree)> owner(arguments, &LocalFree);
		if (count < 1)
			throw std::runtime_error("Native application arguments are empty");
		result.reserve(static_cast<size_t>(count));
		for (int index = 0; index < count; ++index)
		{
			const auto bytes =
				WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, arguments[index], -1, nullptr, 0, nullptr, nullptr);
			if (!bytes)
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
										"Application argument is not valid Unicode");
			std::string text(static_cast<size_t>(bytes), '\0');
			if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, arguments[index], -1, text.data(), bytes, nullptr,
									nullptr) != bytes)
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
										"Cannot convert application argument to UTF-8");
			text.pop_back(); // The API's byte count includes its terminating NUL.
			result.push_back(std::move(text));
		}
#else
		if (argc < 0 || (argc && !argv))
			throw std::invalid_argument("Invalid application argument array");
		result.reserve(static_cast<size_t>(argc));
		for (int index = 0; index < argc; ++index)
		{
			if (!argv[index])
				throw std::invalid_argument("Application argument cannot be null");
			result.emplace_back(argv[index]);
		}
#endif
		return result;
	}

}
