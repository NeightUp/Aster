#include "Aster/Editor/ViewportImage.h"
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace Aster
{
	std::string EncodeViewportImage(const ImagePixels& image)
	{
		if (!image.Width || !image.Height || image.Width > 1024 || image.Height > 1024 ||
			image.RGBA.size() != static_cast<size_t>(image.Width) * image.Height * 4)
			throw std::invalid_argument("Viewport capture must contain exact RGBA8 pixels within [1,1024]");
		constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
		std::string encoded;
		encoded.reserve((image.RGBA.size() + 2) / 3 * 4);
		for (size_t index = 0; index < image.RGBA.size(); index += 3)
		{
			const uint32_t first = image.RGBA[index];
			const bool hasSecond = index + 1 < image.RGBA.size();
			const bool hasThird = index + 2 < image.RGBA.size();
			const uint32_t second = hasSecond ? image.RGBA[index + 1] : 0;
			const uint32_t third = hasThird ? image.RGBA[index + 2] : 0;
			encoded.push_back(alphabet[first >> 2]);
			encoded.push_back(alphabet[((first & 3) << 4) | (second >> 4)]);
			encoded.push_back(hasSecond ? alphabet[((second & 15) << 2) | (third >> 6)] : '=');
			encoded.push_back(hasThird ? alphabet[third & 63] : '=');
		}
		return nlohmann::json{{"format", "aster.viewport.image"},
							  {"version", 1},
							  {"width", image.Width},
							  {"height", image.Height},
							  {"pixelFormat", "rgba8"},
							  {"origin", "top-left"},
							  {"encoding", "base64"},
							  {"data", std::move(encoded)}}
			.dump();
	}
}
