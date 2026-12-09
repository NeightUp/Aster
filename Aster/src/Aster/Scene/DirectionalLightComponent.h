#pragma once
#include <cmath>
#include <glm/glm.hpp>
#include <stdexcept>

namespace Aster
{
	// Linear RGB chromaticity times a bounded radiance multiplier. The owning
	// entity's rotation aims local -Z along light travel; position/scale are ignored.
	struct DirectionalLightComponent
	{
		glm::vec3 Color{1};
		float Intensity = 3;
		void Validate() const
		{
			for (int channel = 0; channel < 3; ++channel)
				if (!std::isfinite(Color[channel]) || Color[channel] < 0 || Color[channel] > 1)
					throw std::invalid_argument("Directional light color must be linear RGB in [0,1]");
			if (!std::isfinite(Intensity) || Intensity < 0 || Intensity > 1000000)
				throw std::invalid_argument("Directional light intensity must be in [0,1000000]");
		}
	};
}
