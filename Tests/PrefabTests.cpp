#include "Aster/Audio/AudioSourceComponent.h"
#include "Aster/Physics/PhysicsComponents.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/DirectionalLightComponent.h"
#include "Aster/Scene/EnvironmentComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/Prefab.h"
#include "Aster/Scene/RenderSettingsComponent.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/ScriptComponent.h"
#include <iostream>
#include <limits>
#include <nlohmann/json.hpp>
#include <source_location>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Prefab check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected invalid prefab rejection");
	}
}
int main(int argc, char** argv)
{
	try
	{
		Check(argc == 2);
		Check(Aster::LoadPrefab(argv[1], "Physics.aster.json")->GetEntityCount() == 6);
		Reject([&] { Aster::LoadPrefab(argv[1], "../GameEngineDoc.md"); });
		Aster::Scene source, destination;
		auto original = source.CreateEntity("All components");
		source.AddComponent<Aster::TransformComponent>(original).Position = {1, 2, 3};
		source.AddComponent<Aster::CameraComponent>(original);
		source.AddComponent<Aster::DirectionalLightComponent>(original);
		source.AddComponent<Aster::EnvironmentComponent>(original, "Assets/Studio.hdr", 2.0f, 0.5f);
		source.AddComponent<Aster::MeshRendererComponent>(original, "Assets/Model.glb", 3);
		source.AddComponent<Aster::RenderSettingsComponent>(original);
		source.AddComponent<Aster::RigidBodyComponent>(original).Mass = 2;
		source.AddComponent<Aster::ColliderComponent>(original).Shape = Aster::ColliderShape::Capsule;
		source.AddComponent<Aster::ScriptComponent>(original, "Scripts/Test.lua");
		source.AddComponent<Aster::AudioSourceComponent>(original, "Tone.wav", 0.5f, true, false, true);
		auto untagged = source.CreateEntity();
		source.RemoveComponent<Aster::TagComponent>(untagged);
		auto existing = destination.CreateEntity("Existing");
		auto* reference = &destination.AddComponent<Aster::TransformComponent>(existing);
		auto created = Aster::InstantiatePrefab(destination, source, {10, 0, 0});
		Check(created.size() == 2 && destination.GetEntityCount() == 3);
		Check(reference == &destination.GetComponent<Aster::TransformComponent>(existing));
		Check(destination.GetUUID(created[0]) != source.GetUUID(original));
		Check(!destination.IsAlive(original) && !source.IsAlive(created[0]));
		Check(destination.GetComponent<Aster::TransformComponent>(created[0]).Position == glm::vec3(11, 2, 3));
		Check(!destination.HasComponent<Aster::TagComponent>(created[1]));
		Check(destination.GetComponent<Aster::TransformComponent>(created[1]).Position == glm::vec3(10, 0, 0));
		auto sourceJson = nlohmann::json::parse(Aster::SceneSerializer::Serialize(source));
		auto targetJson = nlohmann::json::parse(Aster::SceneSerializer::Serialize(destination));
		sourceJson["entities"][0]["components"]["Transform"]["position"] = {11, 2, 3};
		Check(sourceJson["entities"][0]["components"] == targetJson["entities"][1]["components"]);
		auto previous = Aster::SceneSerializer::Serialize(destination);
		Reject([&] { Aster::InstantiatePrefab(destination, source); }); // duplicate environment/settings
		Check(Aster::SceneSerializer::Serialize(destination) == previous);
		Reject([&] { Aster::InstantiatePrefab(destination, source, {std::numeric_limits<float>::infinity(), 0, 0}); });
		Check(Aster::SceneSerializer::Serialize(destination) == previous);
		Aster::Scene repeated, simple;
		auto entity = simple.CreateEntity("Repeated");
		simple.RemoveComponent<Aster::TagComponent>(entity);
		auto one = Aster::InstantiatePrefab(repeated, simple);
		auto two = Aster::InstantiatePrefab(repeated, simple);
		Check(repeated.GetUUID(one[0]) != repeated.GetUUID(two[0]));
		Check(!repeated.HasComponent<Aster::TagComponent>(one[0]) &&
			  !repeated.HasComponent<Aster::TransformComponent>(one[0]));
		auto self = Aster::InstantiatePrefab(simple, simple);
		Check(self.size() == 1 && simple.GetEntityCount() == 2);
		Aster::Scene excessive;
		for (int index = 0; index < 1025; ++index)
			excessive.CreateEntity();
		Reject([&] { Aster::InstantiatePrefab(destination, excessive); });
		Check(Aster::SceneSerializer::Serialize(destination) == previous);
		std::cout << "Prefab component preservation, identity remapping, offsets and atomic validation passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
