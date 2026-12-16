#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

int main(int argc, char** argv)
{
	if (argc != 2)
		return 1;
	std::ifstream font(argv[1], std::ios::binary);
	const std::vector<unsigned char> data{std::istreambuf_iterator<char>(font), {}};
	stbtt_fontinfo info{};
	if (data.empty() || !stbtt_InitFont(&info, data.data(), 0))
		return 1;
	const float scale = stbtt_ScaleForMappingEmToPixels(&info, 48);
	for (int code = 32; code <= 126; ++code)
	{
		int advance, width, height, xOffset, yOffset;
		stbtt_GetCodepointHMetrics(&info, code, &advance, nullptr);
		auto* pixels = stbtt_GetCodepointBitmap(&info, scale, scale, code, &width, &height, &xOffset, &yOffset);
		std::cout << advance * scale;
		for (int y = 0; y < height; ++y)
			for (int x = 0; x < width;)
			{
				if (pixels[y * width + x] < 128)
				{
					++x;
					continue;
				}
				const int start = x++;
				while (x < width && pixels[y * width + x] >= 128)
					++x;
				std::cout << ' ' << start + xOffset << ' ' << -yOffset - y - 1 << ' ' << x - start;
			}
		stbtt_FreeBitmap(pixels, nullptr);
		std::cout << '\n';
	}
}
