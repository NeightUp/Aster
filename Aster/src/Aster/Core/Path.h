#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace Aster
{

	// Interpret text as UTF-8 rather than the Windows ANSI code page. No I/O or
	// canonicalization is performed; normal filesystem path validation still applies.
	inline std::filesystem::path PathFromUTF8(std::string_view text)
	{
		std::u8string bytes;
		bytes.reserve(text.size());
		for (char byte : text)
			bytes.push_back(static_cast<char8_t>(byte));
		return std::filesystem::path(bytes);
	}

	inline std::string PathToUTF8(const std::filesystem::path& path)
	{
		std::string text;
		for (char8_t byte : path.generic_u8string())
			text.push_back(static_cast<char>(byte));
		return text;
	}

}
