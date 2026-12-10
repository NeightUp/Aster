#pragma once

#include "Aster/Assets/ImageDecoder.h"
#include <string>

namespace Aster
{
	// Encodes owned top-left-first display RGBA8 pixels for the agent transport.
	// Both dimensions must be in [1,1024]; byte count must match exactly.
	// No scene, GPU, filesystem or transport state is accessed.
	std::string EncodeViewportImage(const ImagePixels& image);
}
