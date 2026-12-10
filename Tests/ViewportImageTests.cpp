#include "Aster/Editor/ViewportImage.h"
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>
#include <stdexcept>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Viewport image check failed at line " + std::to_string(location.line()));
	}
}

int main()
{
	try
	{
		Aster::ImagePixels image{1, 1, {0, 1, 2, 255}};
		const auto original = image.RGBA;
		auto encoded = nlohmann::json::parse(Aster::EncodeViewportImage(image));
		Check(encoded.at("format") == "aster.viewport.image" && encoded.at("version") == 1 &&
			  encoded.at("width") == 1 && encoded.at("height") == 1 && encoded.at("pixelFormat") == "rgba8" &&
			  encoded.at("origin") == "top-left" && encoded.at("encoding") == "base64" &&
			  encoded.at("data") == "AAEC/w==" && image.RGBA == original);
		image = {2, 1, {0, 1, 2, 3, 4, 5, 6, 7}};
		Check(nlohmann::json::parse(Aster::EncodeViewportImage(image)).at("data") == "AAECAwQFBgc=");
		image = {1, 3, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};
		Check(nlohmann::json::parse(Aster::EncodeViewportImage(image)).at("data") == "AAECAwQFBgcICQoL");
		for (const auto& invalid : {Aster::ImagePixels{}, Aster::ImagePixels{0, 1, {}}, Aster::ImagePixels{1, 1025, {}},
									Aster::ImagePixels{1025, 1, {}}, Aster::ImagePixels{1, 1, {0, 0, 0}},
									Aster::ImagePixels{1, 1, {0, 0, 0, 0, 0}}})
		{
			bool rejected = false;
			try
			{
				(void)Aster::EncodeViewportImage(invalid);
			}
			catch (const std::invalid_argument&)
			{
				rejected = true;
			}
			Check(rejected);
		}
		image = {1024, 1024, std::vector<uint8_t>(1024 * 1024 * 4, 255)};
		const auto maximum = Aster::EncodeViewportImage(image);
		Check(maximum.size() < 6 * 1024 * 1024);
		encoded = nlohmann::json::parse(maximum);
		Check(encoded.at("data").get_ref<const std::string&>().size() == (image.RGBA.size() + 2) / 3 * 4);
		std::cout << "Viewport image metadata, byte ownership, base64 padding and bounds passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
