#pragma once

#include "Aster/Assets/ModelAsset.h"

namespace Aster
{

	// Returns an isolated MikkTSpace mesh, splitting vertices at tangent seams.
	// Uses the selected raw UV set, as for authored glTF tangents. Normals must be
	// finite and nonzero. Degenerate UVs receive a deterministic orthogonal basis.
	// Limits include generated seam vertices; failure leaves the source unchanged.
	MeshPrimitive GenerateTangents(const MeshPrimitive& source, int texCoord = 0, size_t maxVertices = 1000000);

}
