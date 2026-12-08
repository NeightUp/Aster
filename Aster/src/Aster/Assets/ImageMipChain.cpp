#include "Aster/Assets/ImageMipChain.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace Aster
{

	std::vector<ImagePixels> BuildImageMipChain(const ImagePixels& source, ImageColorSpace colorSpace)
	{
		uint64_t pixels = static_cast<uint64_t>(source.Width) * source.Height;
		if (!source.Width || !source.Height || source.Width > 16384 || source.Height > 16384 || pixels > 16777216 ||
			pixels * 4 != source.RGBA.size())
			throw std::invalid_argument("Invalid mip source dimensions or pixel data");
		static const std::array<double, 256> s_Linear = []
		{
			std::array<double, 256> values{};
			for (size_t index = 0; index < values.size(); ++index)
			{
				double value = static_cast<double>(index) / 255.0;
				values[index] = value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
			}
			return values;
		}();
		std::vector<ImagePixels> result{source};
		while (result.back().Width > 1 || result.back().Height > 1)
		{
			const auto& previous = result.back();
			ImagePixels next{std::max(1u, previous.Width / 2), std::max(1u, previous.Height / 2), {}};
			next.RGBA.resize(static_cast<size_t>(next.Width) * next.Height * 4);
			for (uint32_t y = 0; y < next.Height; ++y)
				for (uint32_t x = 0; x < next.Width; ++x)
				{
					double left = static_cast<double>(x) * previous.Width / next.Width;
					double right = static_cast<double>(x + 1) * previous.Width / next.Width;
					double top = static_cast<double>(y) * previous.Height / next.Height;
					double bottom = static_cast<double>(y + 1) * previous.Height / next.Height;
					std::array<double, 4> sum{};
					for (uint32_t row = static_cast<uint32_t>(top); row < static_cast<uint32_t>(std::ceil(bottom));
						 ++row)
						for (uint32_t column = static_cast<uint32_t>(left);
							 column < static_cast<uint32_t>(std::ceil(right)); ++column)
						{
							double weight = (std::min(right, static_cast<double>(column + 1)) -
											 std::max(left, static_cast<double>(column))) *
											(std::min(bottom, static_cast<double>(row + 1)) -
											 std::max(top, static_cast<double>(row)));
							size_t offset = (static_cast<size_t>(row) * previous.Width + column) * 4;
							for (size_t channel = 0; channel < 4; ++channel)
							{
								auto value = previous.RGBA[offset + channel];
								sum[channel] += weight * (colorSpace == ImageColorSpace::SRGB && channel < 3
															  ? s_Linear[value]
															  : static_cast<double>(value) / 255.0);
							}
						}
					for (size_t channel = 0; channel < 4; ++channel)
					{
						double value = sum[channel] / ((right - left) * (bottom - top));
						if (colorSpace == ImageColorSpace::SRGB && channel < 3)
							value = value <= 0.0031308 ? value * 12.92 : 1.055 * std::pow(value, 1.0 / 2.4) - 0.055;
						next.RGBA[(static_cast<size_t>(y) * next.Width + x) * 4 + channel] =
							static_cast<uint8_t>(std::lround(std::clamp(value, 0.0, 1.0) * 255));
					}
				}
			result.push_back(std::move(next));
		}
		return result;
	}

}
