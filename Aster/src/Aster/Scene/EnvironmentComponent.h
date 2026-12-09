#pragma once

#include "Aster/Assets/AssetPath.h"
#include <cmath>
#include <stdexcept>
#include <string>

namespace Aster
{

	// A scene has at most one environment. Rotation is right-handed around +Y;
	// the entity transform does not affect this distant illumination.
	struct EnvironmentComponent
	{
		std::string AssetPath;
		float Intensity = 1;
		float RotationRadians = 0;
		void Validate() const
		{
			ValidateAssetPath(AssetPath);
			if (!std::isfinite(Intensity) || Intensity < 0 || Intensity > 10000 || !std::isfinite(RotationRadians))
				throw std::invalid_argument("Invalid environment intensity [0,10000] or rotation");
		}
	};

}
