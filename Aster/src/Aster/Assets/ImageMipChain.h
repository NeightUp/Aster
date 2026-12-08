#pragma once

#include "Aster/Assets/ImageDecoder.h"

namespace Aster
{

	enum class ImageColorSpace
	{
		Linear,
		SRGB
	};

	// Area-filtered RGBA mip chain, including the source level. Alpha is always linear.
	std::vector<ImagePixels> BuildImageMipChain(const ImagePixels& source, ImageColorSpace colorSpace);

}
