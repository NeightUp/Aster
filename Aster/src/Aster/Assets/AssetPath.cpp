#include "Aster/Assets/AssetPath.h"
#include <algorithm>
#include <stdexcept>
#include <string>

namespace Aster
{
	void ValidateAssetPath(std::string_view path)
	{
		if (path.empty() || path.size() > 4096 || path.find_first_of("\\:<>\"|?*") != std::string_view::npos)
			throw std::invalid_argument("Expected a portable project-relative asset path");
		for (char character : path)
			if (static_cast<unsigned char>(character) < 32 || character == 127)
				throw std::invalid_argument("Asset path contains control characters");
		for (size_t start = 0;;)
		{
			const auto end = path.find('/', start);
			const auto segment = path.substr(start, end == std::string_view::npos ? end : end - start);
			if (segment.empty() || segment == "." || segment == ".." || segment.back() == '.' || segment.back() == ' ')
				throw std::invalid_argument("Asset path contains an invalid segment");
			std::string base(segment.substr(0, segment.find('.')));
			std::transform(base.begin(), base.end(), base.begin(),
						   [](unsigned char character)
						   {
							   return static_cast<char>(character >= 'a' && character <= 'z' ? character - 'a' + 'A'
																							 : character);
						   });
			while (!base.empty() && base.back() == ' ')
				base.pop_back();
			const bool numberedDevice = base.starts_with("COM") || base.starts_with("LPT");
			if (base == "CON" || base == "PRN" || base == "AUX" || base == "NUL" || base == "CONIN$" ||
				base == "CONOUT$" ||
				(numberedDevice &&
				 (base.substr(3) == "\xC2\xB9" || base.substr(3) == "\xC2\xB2" || base.substr(3) == "\xC2\xB3")) ||
				(base.size() == 4 && (base.starts_with("COM") || base.starts_with("LPT")) && base[3] >= '1' &&
				 base[3] <= '9'))
				throw std::invalid_argument("Asset path contains a reserved device name");
			if (end == std::string_view::npos)
				break;
			start = end + 1;
		}
	}

	std::filesystem::path ResolveAssetPath(const std::filesystem::path& root, std::string_view path)
	{
		ValidateAssetPath(path);
		const auto canonicalRoot = std::filesystem::canonical(root);
		std::u8string utf8;
		utf8.reserve(path.size());
		for (char character : path)
			utf8.push_back(static_cast<char8_t>(character));
		const auto resolved = std::filesystem::canonical(canonicalRoot / std::filesystem::path(utf8));
		const auto relative = resolved.lexically_relative(canonicalRoot);
		if (relative.empty() || relative.is_absolute() || *relative.begin() == ".." ||
			!std::filesystem::is_regular_file(resolved))
			throw std::invalid_argument("Asset must resolve to a file within the project root");
		return resolved;
	}
}
