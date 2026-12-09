#pragma once
#include "Aster/Assets/AssetPath.h"
#include "Aster/Scene/Scene.h"
#include <glm/glm.hpp>

namespace Aster
{
	struct AudioSourceComponent
	{
		std::string Asset;
		float Volume = 1;
		bool Loop = false, Spatial = true, AutoPlay = true;
		bool operator==(const AudioSourceComponent&) const = default;
		void Validate() const;
	};
	struct AudioSourceDefinition
	{
		Entity Handle;
		UUID ID;
		AudioSourceComponent Source;
		glm::vec3 Position{0};
	};
	// Pure preflight, including the 256-source scene limit and transform bounds.
	std::vector<AudioSourceDefinition> PrepareAudioSources(const Scene& scene);
}
