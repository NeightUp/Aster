#include "Aster/Scene/SceneLighting.h"
#include "Aster/Scene/SceneSerializer.h"
#include <iostream>
#include <limits>
#include <nlohmann/json.hpp>
#include <source_location>
#include <string>
#include <utility>
#include <vector>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Render settings check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected invalid render settings rejection");
	}
}
int main()
{
	try
	{
		Aster::Scene scene;
		auto defaults = Aster::PrepareRenderSettings(scene);
		Check(defaults.ExposureEV == 0 && defaults.ShadowsEnabled && defaults.AmbientOcclusionEnabled);
		auto entity = scene.CreateEntity("Rendering");
		auto& settings = scene.AddComponent<Aster::RenderSettingsComponent>(entity);
		settings = {2, false, false, 2, 0.1f, 3};
		auto text = Aster::SceneSerializer::Serialize(scene);
		auto loaded = Aster::SceneSerializer::Deserialize(text);
		Check(Aster::SceneSerializer::Serialize(*loaded) == text);
		auto prepared = Aster::PrepareRenderSettings(*loaded);
		Check(prepared.ExposureEV == 2 && !prepared.ShadowsEnabled && !prepared.AmbientOcclusionEnabled &&
			  prepared.AmbientRadius == 2 && prepared.AmbientBias == 0.1f && prepared.AmbientStrength == 3);
		using Json = nlohmann::json;
		auto document = Json::parse(text);
		for (const auto& [path, value] :
			 std::vector<std::pair<std::string, Json>>{{"/exposure", 17},
													   {"/exposure", -17},
													   {"/exposure", true},
													   {"/shadows", 1},
													   {"/ambientOcclusion/enabled", "true"},
													   {"/ambientOcclusion/radius", 0},
													   {"/ambientOcclusion/radius", 10001},
													   {"/ambientOcclusion/bias", -1},
													   {"/ambientOcclusion/bias", 3},
													   {"/ambientOcclusion/strength", 5},
													   {"/ambientOcclusion/strength", nullptr}})
		{
			auto invalid = document;
			invalid["entities"][0]["components"]["RenderSettings"][Json::json_pointer(path)] = value;
			Reject([&] { Aster::SceneSerializer::Deserialize(invalid.dump()); });
		}
		auto invalid = document;
		invalid["entities"][0]["components"]["RenderSettings"]["ambientOcclusion"]["extra"] = 0;
		Reject([&] { Aster::SceneSerializer::Deserialize(invalid.dump()); });
		invalid = document;
		invalid["entities"][0]["components"]["RenderSettings"].erase("exposure");
		Reject([&] { Aster::SceneSerializer::Deserialize(invalid.dump()); });
		auto duplicate = document["entities"][0];
		duplicate["id"] = Aster::UUID::Generate().ToString();
		document["entities"].push_back(duplicate);
		Reject([&] { Aster::SceneSerializer::Deserialize(document.dump()); });
		settings.ExposureEV = std::numeric_limits<float>::quiet_NaN();
		Reject([&] { Aster::SceneSerializer::Serialize(scene); });
		settings = {};
		auto other = scene.CreateEntity("Duplicate");
		scene.AddComponent<Aster::RenderSettingsComponent>(other);
		Reject([&] { Aster::PrepareRenderSettings(scene); });
		Reject([&] { Aster::SceneSerializer::Serialize(scene); });
		scene.DestroyEntity(other);
		scene.RemoveComponent<Aster::RenderSettingsComponent>(entity);
		Check(Aster::PrepareRenderSettings(scene).ExposureEV == 0);
		std::cout << "Scene rendering settings defaults, persistence, validation and uniqueness passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
