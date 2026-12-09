#pragma once
#include <cmath>
#include <stdexcept>

namespace Aster
{
	// One optional scene-wide settings component; entity transforms are ignored.
	struct RenderSettingsComponent
	{
		float ExposureEV = 0;
		bool ShadowsEnabled = true;
		bool AmbientOcclusionEnabled = true;
		float AmbientRadius = 0.5f, AmbientBias = 0.02f, AmbientStrength = 1;
		void Validate() const
		{
			if (!std::isfinite(ExposureEV) || ExposureEV < -16 || ExposureEV > 16)
				throw std::invalid_argument("Exposure must be finite stops in [-16,16]");
			if (!std::isfinite(AmbientRadius) || AmbientRadius < 0.001f || AmbientRadius > 10000 ||
				!std::isfinite(AmbientBias) || AmbientBias < 0 || AmbientBias > AmbientRadius ||
				!std::isfinite(AmbientStrength) || AmbientStrength < 0 || AmbientStrength > 4)
				throw std::invalid_argument("Invalid ambient radius, bias or strength");
		}
	};
}
