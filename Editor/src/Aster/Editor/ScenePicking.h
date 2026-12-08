#pragma once
#include "Aster/Assets/SceneAssets.h"
#include <optional>
#include <span>

namespace Aster
{
	// CPU geometry selection over immutable SceneAssets snapshots. Coordinates are
	// normalized from the image's top-left. Respects camera clipping and face culling;
	// alpha-mask texel holes are not sampled. At most 3 million triangles per query.
	std::optional<UUID> PickSceneMesh(std::span<const SceneMesh> meshes, const glm::mat4& viewProjection,
									  glm::vec2 coordinates);
}
