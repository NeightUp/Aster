#include "Aster/Physics/PhysicsScene.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/DirectionalLightComponent.h"
#include "Aster/Scene/EnvironmentComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/SceneSerializer.h"
#include "Aster/Scene/TransformComponent.h"

#include <nlohmann/json.hpp>

#include <iostream>
#include <set>
#include <source_location>
#include <stdexcept>
#include <string>

namespace
{

	using Json = nlohmann::json;

	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Persistence check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected invalid persistence input to be rejected");
	}

	void PhysicsDocuments()
	{
		Aster::Scene scene;
		auto entity = scene.CreateEntity("Body");
		scene.AddComponent<Aster::TransformComponent>(entity);
		scene.AddComponent<Aster::RigidBodyComponent>(entity);
		scene.AddComponent<Aster::ColliderComponent>(entity);
		auto valid = Json::parse(Aster::SceneSerializer::Serialize(scene));
		auto reject = [&](auto edit)
		{
			auto changed = valid;
			edit(changed["entities"][0]["components"]);
			Reject([&] { Aster::SceneSerializer::Deserialize(changed.dump()); });
		};
		reject([](Json& c) { c["RigidBody"]["motion"] = "unknown"; });
		reject([](Json& c) { c["RigidBody"]["sensor"] = 1; });
		reject([](Json& c) { c["RigidBody"]["continuous"] = "true"; });
		reject([](Json& c) { c["RigidBody"]["mass"] = 0; });
		reject([](Json& c) { c["RigidBody"]["friction"] = 2; });
		reject([](Json& c) { c["RigidBody"]["restitution"] = -1; });
		reject([](Json& c) { c["RigidBody"]["gravityScale"] = 11; });
		reject([](Json& c) { c["RigidBody"]["linearVelocity"] = {10001, 0, 0}; });
		reject([](Json& c) { c["Collider"]["shape"] = "mesh"; });
		reject([](Json& c) { c["Collider"]["halfExtents"] = {0, 1, 1}; });
		reject([](Json& c) { c["Collider"]["radius"] = 1; });
		reject([](Json& c) { c["Collider"] = {{"shape", "sphere"}, {"radius", -1}}; });
		reject([](Json& c) { c["Collider"] = {{"shape", "capsule"}, {"radius", 1}, {"halfHeight", 0}}; });
		reject([](Json& c) { c.erase("RigidBody"); });
		reject([](Json& c) { c.erase("Collider"); });
		reject([](Json& c) { c.erase("Transform"); });
		reject([](Json& c) { c["Transform"]["scale"] = {0, 1, 1}; });
		reject([](Json& c) { c["Transform"]["position"] = {1000001, 0, 0}; });
		for (size_t index = 1; index <= Aster::MaxPhysicsBodies; ++index)
		{
			auto extra = scene.CreateEntity();
			scene.AddComponent<Aster::TransformComponent>(extra);
			scene.AddComponent<Aster::RigidBodyComponent>(extra);
			scene.AddComponent<Aster::ColliderComponent>(extra);
		}
		Reject([&] { Aster::PreparePhysicsBodies(scene); });
	}

	void UUIDs()
	{
		Aster::UUID nil;
		Check(nil.IsNil());
		Check(nil.ToString() == "00000000-0000-0000-0000-000000000000");
		auto canonical = Aster::UUID::Parse("00112233-4455-4677-8899-aAbBcCdDeEfF");
		Check(canonical.ToString() == "00112233-4455-4677-8899-aabbccddeeff");
		for (auto text : {"", "0", "00112233445546778899aabbccddeeff", "00112233_4455-4677-8899-aabbccddeeff",
						  "z0112233-4455-4677-8899-aabbccddeeff"})
			Reject([&] { Aster::UUID::Parse(text); });
		std::set<Aster::UUID> ids;
		for (int index = 0; index < 10000; ++index)
		{
			auto id = Aster::UUID::Generate();
			auto text = id.ToString();
			Check(!id.IsNil() && text[14] == '4');
			Check(text[19] == '8' || text[19] == '9' || text[19] == 'a' || text[19] == 'b');
			Check(Aster::UUID::Parse(text) == id);
			Check(ids.insert(id).second);
		}
		Aster::Scene scene;
		auto entity = scene.CreateEntityWithUUID(canonical, "Persistent");
		Check(scene.GetUUID(entity) == canonical && scene.FindEntity(canonical) == entity);
		Reject([&] { scene.CreateEntityWithUUID(canonical); });
		Reject([&] { scene.CreateEntityWithUUID({}); });
		Check(scene.GetEntityCount() == 1);
		Aster::Scene other;
		auto otherEntity = other.CreateEntityWithUUID(canonical);
		Check(otherEntity != entity);
		scene.DestroyEntity(entity);
		Check(!scene.IsAlive(scene.FindEntity(canonical)));
		Reject([&] { scene.GetUUID(entity); });
		auto restored = scene.CreateEntityWithUUID(canonical);
		Check(restored != entity && !scene.IsAlive(entity));
		Check(scene.FindEntity(canonical) == restored);
	}

	void RoundTrip()
	{
		Aster::Scene empty;
		Check(Aster::SceneSerializer::Deserialize(Aster::SceneSerializer::Serialize(empty))->GetEntityCount() == 0);
		Aster::Scene source;
		auto camera = source.CreateEntity("Camera \"one\"\n");
		source.AddComponent<Aster::TransformComponent>(camera).Position = {1, 2, 3};
		source.AddComponent<Aster::CameraComponent>(camera).FarClip = 500;
		auto object = source.CreateEntity("Object");
		source.AddComponent<Aster::TransformComponent>(object).Scale = {2, -3, 4};
		source.AddComponent<Aster::MeshRendererComponent>(object, "Models/Triangle.gltf", 0);
		source.AddComponent<Aster::EnvironmentComponent>(object, "Environments/Studio.hdr", 2.0f, 0.5f);
		source.AddComponent<Aster::DirectionalLightComponent>(object, glm::vec3(0.2f, 0.5f, 1), 7.0f);
		source.RemoveComponent<Aster::TagComponent>(object);
		auto text = Aster::SceneSerializer::Serialize(source);
		auto loaded = Aster::SceneSerializer::Deserialize(text);
		Check(loaded->GetEntityCount() == 2);
		Check(!loaded->IsAlive(camera));
		auto loadedCamera = loaded->FindEntity(source.GetUUID(camera));
		Check(loaded->GetComponent<Aster::TagComponent>(loadedCamera).Tag ==
			  source.GetComponent<Aster::TagComponent>(camera).Tag);
		Check(loaded->GetComponent<Aster::TransformComponent>(loadedCamera).Position == glm::vec3(1, 2, 3));
		Check(loaded->GetComponent<Aster::CameraComponent>(loadedCamera).FarClip == 500);
		auto loadedObject = loaded->FindEntity(source.GetUUID(object));
		Check(!loaded->HasComponent<Aster::TagComponent>(loadedObject));
		Check(loaded->GetComponent<Aster::TransformComponent>(loadedObject).Scale == glm::vec3(2, -3, 4));
		Check(loaded->GetComponent<Aster::MeshRendererComponent>(loadedObject).AssetPath == "Models/Triangle.gltf");
		const auto& environment = loaded->GetComponent<Aster::EnvironmentComponent>(loadedObject);
		Check(environment.AssetPath == "Environments/Studio.hdr" && environment.Intensity == 2 &&
			  environment.RotationRadians == 0.5f);
		Check(Aster::SceneSerializer::Serialize(*loaded) == text);
		auto invalidLight = Json::parse(text);
		auto& lightJSON = invalidLight["entities"][1]["components"]["DirectionalLight"];
		lightJSON["intensity"] = -1;
		Reject([&] { Aster::SceneSerializer::Deserialize(invalidLight.dump()); });
		lightJSON["intensity"] = 1000001;
		Reject([&] { Aster::SceneSerializer::Deserialize(invalidLight.dump()); });
		lightJSON["intensity"] = 3;
		lightJSON["color"] = {1, -0.1, 0};
		Reject([&] { Aster::SceneSerializer::Deserialize(invalidLight.dump()); });
		lightJSON["color"] = {1, 0};
		Reject([&] { Aster::SceneSerializer::Deserialize(invalidLight.dump()); });
		lightJSON["color"] = {1, 1, 1};
		lightJSON["unknown"] = 0;
		Reject([&] { Aster::SceneSerializer::Deserialize(invalidLight.dump()); });
		lightJSON.erase("unknown");
		const auto extraLight = lightJSON;
		for (int index = 0; index < 4; ++index)
			invalidLight["entities"].push_back(
				{{"id", Aster::UUID::Generate().ToString()}, {"components", {{"DirectionalLight", extraLight}}}});
		Reject([&] { Aster::SceneSerializer::Deserialize(invalidLight.dump()); });
		source.AddComponent<Aster::EnvironmentComponent>(camera, "Environments/Other.hdr", 1.0f, 0.0f);
		Reject([&] { Aster::SceneSerializer::Serialize(source); });
		source.RemoveComponent<Aster::EnvironmentComponent>(camera);
		auto invalidEnvironment = Json::parse(text);
		auto& component = invalidEnvironment["entities"][1]["components"]["Environment"];
		component["intensity"] = -1;
		Reject([&] { Aster::SceneSerializer::Deserialize(invalidEnvironment.dump()); });
		component["intensity"] = 10001;
		Reject([&] { Aster::SceneSerializer::Deserialize(invalidEnvironment.dump()); });
		component["intensity"] = 1;
		component["asset"] = "../Outside.hdr";
		Reject([&] { Aster::SceneSerializer::Deserialize(invalidEnvironment.dump()); });
		component["asset"] = "Environments/Studio.hdr";
		invalidEnvironment["entities"][0]["components"]["Environment"] = component;
		Reject([&] { Aster::SceneSerializer::Deserialize(invalidEnvironment.dump()); });
		struct UnsupportedComponent
		{
			int Value = 0;
		};
		source.AddComponent<UnsupportedComponent>(object);
		Reject([&] { Aster::SceneSerializer::Serialize(source); });
	}

	void InvalidDocuments()
	{
		Aster::Scene source;
		auto entity = source.CreateEntity();
		source.AddComponent<Aster::TransformComponent>(entity);
		source.AddComponent<Aster::CameraComponent>(entity);
		source.AddComponent<Aster::MeshRendererComponent>(entity, "Models/Triangle.gltf", 0);
		auto valid = Json::parse(Aster::SceneSerializer::Serialize(source));
		auto rejectChange = [&valid](auto&& mutate)
		{
			auto invalid = valid;
			mutate(invalid);
			Reject([&] { Aster::SceneSerializer::Deserialize(invalid.dump()); });
		};
		for (auto text : {"", "{", "[]", "null", "{}",
						  "{\"format\":\"aster.scene\",\"format\":\"aster.scene\",\"version\":1,\"entities\":[]}"})
			Reject([&] { Aster::SceneSerializer::Deserialize(text); });
		rejectChange([](Json& value) { value["version"] = 2; });
		rejectChange([](Json& value) { value["version"] = 1.0; });
		rejectChange([](Json& value) { value["format"] = "other"; });
		rejectChange([](Json& value) { value["extra"] = true; });
		rejectChange([](Json& value) { value["entities"] = Json::object(); });
		rejectChange(
			[](Json& value)
			{
				auto duplicate = value["entities"][0];
				value["entities"].push_back(duplicate);
			});
		rejectChange([](Json& value) { value["entities"][0]["id"] = "00000000-0000-0000-0000-000000000000"; });
		rejectChange([](Json& value) { value["entities"][0]["id"] = 123; });
		rejectChange([](Json& value) { value["entities"][0]["components"]["Unknown"] = Json::object(); });
		rejectChange([](Json& value) { value["entities"][0]["components"]["Tag"]["name"] = 1; });
		rejectChange([](Json& value)
					 { value["entities"][0]["components"]["Transform"]["position"] = Json::array({1, 2}); });
		rejectChange([](Json& value) { value["entities"][0]["components"]["Transform"]["position"][0] = true; });
		rejectChange([](Json& value) { value["entities"][0]["components"]["Transform"]["position"][0] = 1e100; });
		rejectChange([](Json& value)
					 { value["entities"][0]["components"]["Transform"]["rotation"] = Json::array({0, 0, 0, 0}); });
		rejectChange([](Json& value) { value["entities"][0]["components"]["Camera"]["near"] = -1; });
		rejectChange([](Json& value) { value["entities"][0]["components"]["Camera"]["far"] = 0; });
		rejectChange([](Json& value) { value["entities"][0]["components"]["Camera"].erase("near"); });
		Reject(
			[]
			{ Aster::SceneSerializer::Deserialize(std::string(Aster::SceneSerializer::MaxDocumentBytes + 1, ' ')); });
		Reject([] { Aster::SceneSerializer::Deserialize(std::string(80, '[') + "0" + std::string(80, ']')); });
		for (auto path : {"", "/absolute.gltf", "../escape.gltf", "Models//mesh.gltf", "C:/mesh.gltf",
						  "Models\\mesh.gltf", "./mesh.gltf"})
			rejectChange([&](Json& value) { value["entities"][0]["components"]["MeshRenderer"]["asset"] = path; });
		rejectChange([](Json& value) { value["entities"][0]["components"]["MeshRenderer"]["mesh"] = -1; });
		rejectChange([](Json& value) { value["entities"][0]["components"]["MeshRenderer"]["mesh"] = 4294967296ULL; });
		auto active = Aster::SceneSerializer::Deserialize(valid.dump());
		auto* previous = active.get();
		Reject([&] { active = Aster::SceneSerializer::Deserialize("{}"); });
		Check(active.get() == previous && active->GetEntityCount() == 1);
	}

}

int main()
{
	try
	{
		UUIDs();
		RoundTrip();
		InvalidDocuments();
		PhysicsDocuments();
		std::cout << "UUID lifecycle, scene round-trip, schema validation and transactional loading passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
