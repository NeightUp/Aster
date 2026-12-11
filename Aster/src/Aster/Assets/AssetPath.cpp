#include "Aster/Assets/AssetPath.h"
#include "Aster/Core/Path.h"
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace Aster
{
	namespace
	{
		bool IsValidUTF8(std::string_view text)
		{
			for (size_t index = 0; index < text.size();)
			{
				const auto lead = static_cast<unsigned char>(text[index++]);
				if (lead < 0x80)
					continue;
				const size_t count = lead >= 0xc2 && lead <= 0xdf	? 1
									 : lead >= 0xe0 && lead <= 0xef ? 2
									 : lead >= 0xf0 && lead <= 0xf4 ? 3
																	: 0;
				if (!count || count > text.size() - index)
					return false;
				uint32_t scalar = lead & (0x3fU >> count);
				for (size_t continuation = 0; continuation < count; ++continuation)
				{
					const auto byte = static_cast<unsigned char>(text[index++]);
					if ((byte & 0xc0U) != 0x80)
						return false;
					scalar = (scalar << 6) | (byte & 0x3fU);
				}
				const uint32_t minimum = count == 1 ? 0x80 : count == 2 ? 0x800 : 0x10000;
				if (scalar < minimum || scalar > 0x10ffff || (scalar >= 0xd800 && scalar <= 0xdfff))
					return false;
			}
			return true;
		}
	}

	void ValidateAssetPath(std::string_view path)
	{
		if (path.empty() || path.size() > 4096 || path.find_first_of("\\:<>\"|?*") != std::string_view::npos)
			throw std::invalid_argument("Expected a portable project-relative asset path");
		if (!IsValidUTF8(path))
			throw std::invalid_argument("Asset path must be valid UTF-8");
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
		const auto resolved = std::filesystem::canonical(canonicalRoot / PathFromUTF8(path));
		const auto relative = resolved.lexically_relative(canonicalRoot);
		if (relative.empty() || relative.is_absolute() || *relative.begin() == ".." ||
			!std::filesystem::is_regular_file(resolved))
			throw std::invalid_argument("Asset must resolve to a file within the project root");
		return resolved;
	}
}
