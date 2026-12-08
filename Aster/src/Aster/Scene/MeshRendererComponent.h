#pragma once

#include "Aster/Assets/AssetPath.h"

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
			ValidateAssetPath(AssetPath);
		}
	};

}
