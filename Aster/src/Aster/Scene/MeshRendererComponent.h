#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

namespace Aster
{

	struct MeshRendererComponent
	{
		std::string AssetPath;
		uint32_t MeshIndex = 0;

		void Validate() const
		{
			if (AssetPath.empty() || AssetPath.size() > 4096 || AssetPath.find_first_of("\\:") != std::string::npos ||
				AssetPath.find('\0') != std::string::npos)
				throw std::invalid_argument("Mesh asset must be a portable project-relative path");
			size_t start = 0;
			for (;;)
			{
				auto end = AssetPath.find('/', start);
				auto segment = AssetPath.substr(start, end == std::string::npos ? end : end - start);
				if (segment.empty() || segment == "." || segment == "..")
					throw std::invalid_argument("Mesh asset path contains an empty or traversing segment");
				if (end == std::string::npos)
					break;
				start = end + 1;
			}
		}
	};

}
