#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace Aster
{

	struct ImagePixels
	{
		uint32_t Width = 0, Height = 0;
		std::vector<uint8_t> RGBA;
	};

	struct HDRPixels
	{
		uint32_t Width = 0, Height = 0;
		std::vector<float> RGBA;
	};

	class ImageDecoder
	{
	public:
		// Pixel order is top-left first; no process-global image flip/gamma state is changed.
		static ImagePixels Decode(std::span<const uint8_t> encoded);
		static HDRPixels DecodeHDR(std::span<const uint8_t> encoded);
	};

}
