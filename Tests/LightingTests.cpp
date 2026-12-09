#include "Aster/Scene/DirectionalLightComponent.h"
#include "Aster/Scene/SceneLighting.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scene/ShadowCamera.h"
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
		for (auto direction : {glm::vec3(1, 2, 3), glm::vec3(0, 1, 0), glm::vec3(0, -1, 0), glm::vec3(0, 0, 1)})
			for (auto bounds : {glm::vec3(1), glm::vec3(0), glm::vec3(20, 0.01f, 3)})
			{
				auto matrix = Aster::FitDirectionalShadow(-bounds, bounds, direction);
				Check(std::isfinite(glm::determinant(matrix)) && glm::determinant(matrix) != 0);
				for (int corner = 0; corner < 8; ++corner)
				{
					auto point =
						matrix * glm::vec4(corner & 1 ? bounds.x : -bounds.x, corner & 2 ? bounds.y : -bounds.y,
										   corner & 4 ? bounds.z : -bounds.z, 1);
					Check(std::abs(point.x) < 1 && std::abs(point.y) < 1 && point.z >= 0 && point.z <= 1);
				}
			}
		auto shadow = Aster::FitDirectionalShadow(glm::vec3(-1), glm::vec3(1), {0, 0, 1});
		auto shifted = Aster::FitDirectionalShadow(glm::vec3(-1) + glm::vec3(0.0001f, 0, 0),
												   glm::vec3(1) + glm::vec3(0.0001f, 0, 0), {0, 0, 1});
		Check(std::abs(shadow[3][0] - shifted[3][0]) < 1e-6f);
		Check((shadow * glm::vec4(0, 1, 0, 1)).y < 0);
		Check((shadow * glm::vec4(1, 0, 0, 1)).x > 0);
		Check((shadow * glm::vec4(0, 0, 1, 1)).z < (shadow * glm::vec4(0, 0, -1, 1)).z);
		Reject([] { Aster::FitDirectionalShadow(glm::vec3(1), glm::vec3(-1), {0, 0, 1}); });
		Reject([] { Aster::FitDirectionalShadow(glm::vec3(0), glm::vec3(1), {}); });
		Reject([] { Aster::FitDirectionalShadow(glm::vec3(0), glm::vec3(1), {0, 0, 1}, 3); });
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
		std::cout << "Directional lighting, shadow camera fit, validation and persistence passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
