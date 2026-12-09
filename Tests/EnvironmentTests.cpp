#include "Aster/Assets/EnvironmentMap.h"

#include <cmath>
#include <iostream>
#include <limits>
#include <source_location>
#include <stdexcept>
#include <string>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Environment check failed at line " + std::to_string(location.line()));
	}
	void Near(glm::vec3 actual, glm::vec3 expected)
	{
		Check(glm::length(actual - expected) < 1e-4f);
	}
	template <typename Function>
	void Reject(Function&& function)
	{
		try
		{
			function();
		}
		catch (const std::invalid_argument&)
		{
			return;
		}
		throw std::runtime_error("Expected environment rejection");
	}
	Aster::HDRPixels Constant(uint32_t width, uint32_t height, glm::vec3 color)
	{
		Aster::HDRPixels image{width, height, {}};
		for (size_t pixel = 0; pixel < static_cast<size_t>(width) * height; ++pixel)
			image.RGBA.insert(image.RGBA.end(), {color.r, color.g, color.b, 1});
		return image;
	}
}

int main()
{
	try
	{
		for (auto dimensions : {glm::uvec2(1, 1), glm::uvec2(4, 2), glm::uvec2(7, 5)})
		{
			Aster::EnvironmentMap map(Constant(dimensions.x, dimensions.y, {8, 2, 0.5f}));
			for (auto direction : {glm::vec3(1, 0, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, -1, 0),
								   glm::vec3(0, 0, 1), glm::vec3(0, 0, -1), glm::vec3(1, 2, 3)})
			{
				Near(map.SampleRadiance(direction), {8, 2, 0.5f});
				Near(map.SampleDiffuse(direction), {8, 2, 0.5f});
			}
			for (size_t index = 1; index < 9; ++index)
				Near(map.GetDiffuseCoefficients()[index], {});
		}
		// L=2 on the +X hemisphere. The exact Lambert result E/pi is 1+n.x;
		// all higher odd harmonics vanish under Lambert convolution.
		auto image = Constant(4, 2, {});
		for (size_t row = 0; row < 2; ++row)
			for (size_t column : {size_t(1), size_t(2)})
				image.RGBA[(row * 4 + column) * 4] = 2;
		Aster::EnvironmentMap hemisphere(image);
		for (auto normal :
			 {glm::vec3(1, 0, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, -1, 0), glm::vec3(1, 1, 1)})
			Near(hemisphere.SampleDiffuse(normal), {1 + glm::normalize(normal).x, 0, 0});
		Near(hemisphere.SampleRadiance({1, 0, 0}), {2, 0, 0});
		Near(hemisphere.SampleRadiance({-1, 0, 0}), {});
		// The north-west quarter has independently integrated SH moments:
		// pi/2, pi/4, -pi/4, -pi/4, -1/3, -1/3, 0, 1/3, 0.
		image = Constant(4, 2, {});
		image.RGBA[0] = 1;
		Aster::EnvironmentMap quarter(image);
		const std::array<float, 9> expectedSH{
			0.44311346f, 0.25583168f, -0.25583168f, -0.25583168f, -0.09104570f, -0.09104570f, 0, 0.09104570f, 0};
		for (size_t coefficient = 0; coefficient < expectedSH.size(); ++coefficient)
			Near(quarter.GetDiffuseCoefficients()[coefficient], {expectedSH[coefficient], 0, 0});
		image = Constant(4, 1, {});
		for (size_t column = 0; column < 4; ++column)
			image.RGBA[column * 4] = static_cast<float>(column + 1);
		Aster::EnvironmentMap longitude(image);
		Near(longitude.SampleRadiance({1, 0, 0}), {2.5f, 0, 0});
		Near(longitude.SampleRadiance({0, 0, 1}), {3.5f, 0, 0});
		Near(longitude.SampleRadiance({0, 0, -1}), {1.5f, 0, 0});
		// At the -X seam, bilinear filtering wraps between columns 3 and 0.
		image = Constant(4, 1, {});
		image.RGBA[0] = 2;
		image.RGBA[12] = 6;
		Aster::EnvironmentMap seam(image);
		Near(seam.SampleRadiance({-1, 0, 0}), {4, 0, 0});
		// Different north/south rows expose a vertical inversion.
		image = Constant(1, 2, {});
		image.RGBA[0] = 3;
		image.RGBA[6] = 5;
		Aster::EnvironmentMap poles(image);
		Near(poles.SampleRadiance({0, 1, 0}), {3, 0, 0});
		Near(poles.SampleRadiance({0, -1, 0}), {0, 0, 5});
		Near(poles.SampleRadiance({1, 0, 0}), {1.5f, 0, 2.5f});
		Reject([&] { poles.SampleDiffuse({}); });
		Reject([&] { poles.SampleRadiance({std::numeric_limits<float>::infinity(), 0, 0}); });
		Reject([] { Aster::EnvironmentMap map({}); });
		Reject([] { Aster::EnvironmentMap map({1, 1, {1, 1, 1}}); });
		Reject([] { Aster::EnvironmentMap map(Constant(1, 1, {-1, 0, 0})); });
		Reject([] { Aster::EnvironmentMap map(Constant(1, 1, {std::numeric_limits<float>::quiet_NaN(), 0, 0})); });
		Reject([] { Aster::EnvironmentMap map(Constant(1, 1, {std::numeric_limits<float>::max(), 0, 0})); });
		std::cout << "HDR environment sampling and spherical irradiance checks passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
