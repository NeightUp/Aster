#include "Aster/Assets/ImageDecoder.h"

#include <stb_image.h>

#include <cmath>
#include <memory>
#include <stdexcept>

namespace Aster
{

	namespace
	{
		struct ImageInfo
		{
			int Width = 0, Height = 0, Channels = 0;
		};

		ImageInfo Inspect(std::span<const uint8_t> encoded, bool hdr)
		{
			if (encoded.empty() || encoded.size() > 64 * 1024 * 1024)
				throw std::invalid_argument("Encoded image must contain 1 byte to 64 MiB");
			ImageInfo info;
			auto size = static_cast<int>(encoded.size());
			if (!stbi_info_from_memory(encoded.data(), size, &info.Width, &info.Height, &info.Channels))
				throw std::invalid_argument("Unsupported or malformed image header");
			if (info.Width <= 0 || info.Height <= 0 || info.Width > 16384 || info.Height > 16384 ||
				static_cast<uint64_t>(info.Width) * static_cast<uint64_t>(info.Height) > 16777216)
				throw std::invalid_argument("Image exceeds supported dimension/pixel budget");
			if ((stbi_is_hdr_from_memory(encoded.data(), size) != 0) != hdr)
				throw std::invalid_argument(hdr ? "Expected a Radiance HDR image" : "Use DecodeHDR for HDR images");
			return info;
		}
	}

	ImagePixels ImageDecoder::Decode(std::span<const uint8_t> encoded)
	{
		auto info = Inspect(encoded, false);
		std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
			stbi_load_from_memory(encoded.data(), static_cast<int>(encoded.size()), &info.Width, &info.Height,
								  &info.Channels, 4),
			stbi_image_free);
		if (!pixels)
			throw std::invalid_argument("Image pixel decoding failed");
		ImagePixels result{static_cast<uint32_t>(info.Width), static_cast<uint32_t>(info.Height), {}};
		size_t count = static_cast<size_t>(info.Width) * static_cast<size_t>(info.Height) * 4;
		result.RGBA.assign(pixels.get(), pixels.get() + count);
		return result;
	}

	HDRPixels ImageDecoder::DecodeHDR(std::span<const uint8_t> encoded)
	{
		auto info = Inspect(encoded, true);
		std::unique_ptr<float, decltype(&stbi_image_free)> pixels(
			stbi_loadf_from_memory(encoded.data(), static_cast<int>(encoded.size()), &info.Width, &info.Height,
								   &info.Channels, 4),
			stbi_image_free);
		if (!pixels)
			throw std::invalid_argument("HDR pixel decoding failed");
		HDRPixels result{static_cast<uint32_t>(info.Width), static_cast<uint32_t>(info.Height), {}};
		size_t count = static_cast<size_t>(info.Width) * static_cast<size_t>(info.Height) * 4;
		for (size_t index = 0; index < count; ++index)
			if (!std::isfinite(pixels.get()[index]))
				throw std::invalid_argument("HDR contains non-finite pixels");
		result.RGBA.assign(pixels.get(), pixels.get() + count);
		return result;
	}

}
