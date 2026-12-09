#include "Aster/Scene/DirectionalLightComponent.h"
#include "Aster/Scene/SceneLighting.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scene/TransformComponent.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <source_location>
#include <string>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Lighting check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected invalid directional light rejection");
	}
}

int main()
{
	try
	{
		Aster::Scene scene;
		Check(Aster::PrepareDirectionalLights(scene).size() == 1);
		auto entity = scene.CreateEntity("Key");
		auto& light = scene.AddComponent<Aster::DirectionalLightComponent>(entity);
		light.Color = {1, 0.5f, 0.25f};
		light.Intensity = 8;
		auto prepared = Aster::PrepareDirectionalLights(scene);
		Check(prepared.size() == 1 && prepared[0].Radiance == glm::vec3(8, 4, 2));
		Check(prepared[0].DirectionToLight == glm::vec3(0, 0, 1));
		auto& transform = scene.AddComponent<Aster::TransformComponent>(entity);
		transform.Rotation = glm::angleAxis(glm::radians(90.0f), glm::vec3(0, 1, 0)) * 2.0f;
		transform.Position = {200, -50, 100};
		transform.Scale = {0, -3, 8};
		prepared = Aster::PrepareDirectionalLights(scene);
		Check(glm::length(prepared[0].DirectionToLight - glm::vec3(1, 0, 0)) < 1e-5f);
		auto serialized = Aster::SceneSerializer::Serialize(scene);
		auto loaded = Aster::SceneSerializer::Deserialize(serialized);
		Check(Aster::SceneSerializer::Serialize(*loaded) == serialized);
		Check(glm::length(Aster::PrepareDirectionalLights(*loaded)[0].DirectionToLight - prepared[0].DirectionToLight) <
			  1e-5f);
		light.Intensity = 0;
		Check(Aster::PrepareDirectionalLights(scene)[0].Radiance == glm::vec3(0));
		for (float invalid :
			 {-1.0f, 1000001.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()})
		{
			light.Intensity = invalid;
			Reject([&] { Aster::PrepareDirectionalLights(scene); });
			Reject([&] { Aster::SceneSerializer::Serialize(scene); });
		}
		light.Intensity = 3;
		for (float invalid : {-0.1f, 1.1f, std::numeric_limits<float>::quiet_NaN()})
		{
			light.Color.x = invalid;
			Reject([&] { light.Validate(); });
		}
		light.Color = glm::vec3(1);
		transform.Rotation = {0, 0, 0, 0};
		Reject([&] { Aster::PrepareDirectionalLights(scene); });
		transform.Rotation = {1, 0, 0, 0};
		for (size_t index = 1; index < Aster::MaxDirectionalLights; ++index)
			scene.AddComponent<Aster::DirectionalLightComponent>(scene.CreateEntity("Fill"));
		Check(Aster::PrepareDirectionalLights(scene).size() == 4);
		auto extra = scene.CreateEntity("Over budget");
		scene.AddComponent<Aster::DirectionalLightComponent>(extra);
		Reject([&] { Aster::PrepareDirectionalLights(scene); });
		Reject([&] { Aster::SceneSerializer::Serialize(scene); });
		std::cout << "Directional light validation, orientation, bounds and persistence passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
