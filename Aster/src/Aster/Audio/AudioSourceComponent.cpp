#include "Aster/Audio/AudioSourceComponent.h"
#include "Aster/Scene/TransformComponent.h"
#include <cmath>

namespace Aster
{
	void AudioSourceComponent::Validate() const
	{
		ValidateAssetPath(Asset);
		if (!std::isfinite(Volume) || Volume < 0 || Volume > 4)
			throw std::invalid_argument("Audio volume must be in [0,4]");
	}
	std::vector<AudioSourceDefinition> PrepareAudioSources(const Scene& scene)
	{
		std::vector<AudioSourceDefinition> result;
		for (auto entity : scene.GetEntities())
			if (scene.HasComponent<AudioSourceComponent>(entity))
			{
				if (result.size() == 256)
					throw std::invalid_argument("Scene exceeds 256 audio sources");
				AudioSourceDefinition definition{entity, scene.GetUUID(entity),
												 scene.GetComponent<AudioSourceComponent>(entity)};
				definition.Source.Validate();
				if (scene.HasComponent<TransformComponent>(entity))
				{
					const auto& transform = scene.GetComponent<TransformComponent>(entity);
					(void)transform.GetMatrix();
					definition.Position = transform.Position;
				}
				for (int channel = 0; channel < 3; ++channel)
					if (std::abs(definition.Position[channel]) > 1000000)
						throw std::invalid_argument("Audio position exceeds +/-1000000");
				result.push_back(std::move(definition));
			}
		return result;
	}
}
