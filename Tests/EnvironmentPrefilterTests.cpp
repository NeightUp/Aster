#include "Aster/Assets/EnvironmentPrefilter.h"

#include <cmath>
#include <iostream>
#include <limits>
#include <source_location>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Environment prefilter check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected environment bake rejection");
	}
}

int main()
{
	try
	{
		const std::array<glm::vec3, 6> axes{{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}};
		for (uint32_t face = 0; face < 6; ++face)
			Check(Aster::EnvironmentCubeDirection(face, {0.5f, 0.5f}) == axes[face]);
		Check(Aster::EnvironmentCubeDirection(0, {0, 0.5f}) == Aster::EnvironmentCubeDirection(4, {1, 0.5f}));
		Check(Aster::EnvironmentCubeDirection(0, {0.5f, 0}) == Aster::EnvironmentCubeDirection(2, {1, 0.5f}));
		Check(Aster::EnvironmentCubeDirection(4, {0.5f, 0}) == Aster::EnvironmentCubeDirection(2, {0.5f, 1}));
		Aster::EnvironmentMap constant({1, 1, {8, 2, 0.5f, 1}});
		auto filtered = Aster::PrefilterEnvironment(constant, 8, 64);
		Check(filtered.size() == 4);
		for (size_t level = 0; level < filtered.size(); ++level)
			for (const auto& face : filtered[level])
			{
				Check(face.Width == (8u >> level) && face.Height == face.Width);
				Check(face.RGBA.size() == static_cast<size_t>(face.Width) * face.Height * 4);
				for (size_t pixel = 0; pixel < face.RGBA.size(); pixel += 4)
				{
					Check(std::abs(face.RGBA[pixel] - 8) < 1e-4f);
					Check(std::abs(face.RGBA[pixel + 1] - 2) < 1e-4f);
					Check(std::abs(face.RGBA[pixel + 2] - 0.5f) < 1e-4f && face.RGBA[pixel + 3] == 1);
				}
			}
		Aster::HDRPixels hemisphere{4, 2, std::vector<float>(32, 0)};
		for (size_t pixel = 0; pixel < 8; ++pixel)
			hemisphere.RGBA[pixel * 4] = pixel % 4 == 1 || pixel % 4 == 2 ? 2.0f : 0.0f;
		Aster::EnvironmentMap directional(std::move(hemisphere));
		auto blurred = Aster::PrefilterEnvironment(directional, 8, 256);
		Check(blurred[0][0].RGBA[(4 * 8 + 4) * 4] > 1.9f);
		Check(blurred[0][1].RGBA[(4 * 8 + 4) * 4] < 0.01f);
		Check(blurred.back()[1].RGBA[0] > 0.05f && blurred.back()[1].RGBA[0] < 0.5f);
		// A sub-pixel checkerboard should converge to its mean, rather than
		// aliasing into bright/dark patches when baked at a much lower resolution.
		Aster::HDRPixels checker{256, 128, std::vector<float>(256 * 128 * 4, 1)};
		for (size_t y = 0; y < 128; ++y)
			for (size_t x = 0; x < 256; ++x)
				checker.RGBA[(y * 256 + x) * 4] = (x + y) % 2 ? 8.0f : 0.0f;
		Aster::EnvironmentMap highFrequency(std::move(checker));
		auto antialiased = Aster::PrefilterEnvironment(highFrequency, 8, 64);
		for (const auto& level : antialiased)
			for (const auto& face : level)
				for (size_t pixel = 0; pixel < face.RGBA.size(); pixel += 4)
					Check(std::abs(face.RGBA[pixel] - 4) < 0.02f);
		for (float nv : {0.1f, 0.5f, 1.0f})
		{
			auto integral = Aster::IntegrateEnvironmentBRDF(nv, 0);
			float bias = std::pow(1 - nv, 5.0f);
			Check(std::abs(integral.x - (1 - bias)) < 1e-6f && std::abs(integral.y - bias) < 1e-6f);
		}
		// Fully rough, normal incidence, F0=1: integral_0^1 x/(1+x) dx.
		auto rough = Aster::IntegrateEnvironmentBRDF(1, 1, 4096);
		Check(std::abs(rough.x + rough.y - (1 - std::log(2.0f))) < 0.0005f);
		auto lut = Aster::BuildEnvironmentBRDF(8, 128);
		Check(lut.Width == 8 && lut.Height == 8 && lut.RGBA.size() == 256);
		for (size_t pixel = 0; pixel < lut.RGBA.size(); pixel += 4)
			Check(std::isfinite(lut.RGBA[pixel]) && lut.RGBA[pixel] >= 0 && lut.RGBA[pixel] <= 1.1f &&
				  std::isfinite(lut.RGBA[pixel + 1]) && lut.RGBA[pixel + 1] >= 0 && lut.RGBA[pixel + 1] <= 1.1f &&
				  lut.RGBA[pixel + 2] == 0 && lut.RGBA[pixel + 3] == 1);
		Reject([&] { Aster::PrefilterEnvironment(constant, 3); });
		Reject([&] { Aster::PrefilterEnvironment(constant, 256, 4096); });
		Reject([] { Aster::BuildEnvironmentBRDF(256, 4096); });
		Reject([] { Aster::BuildEnvironmentBRDF(4, 0); });
		Reject([] { Aster::IntegrateEnvironmentBRDF(0, 0.5f); });
		Reject([] { Aster::IntegrateEnvironmentBRDF(1, -0.1f); });
		Reject([] { Aster::EnvironmentCubeDirection(6, {0.5f, 0.5f}); });
		Reject([] { Aster::EnvironmentCubeDirection(0, {std::numeric_limits<float>::quiet_NaN(), 0}); });
		std::cout << "GGX environment prefilter and split-sum BRDF checks passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
