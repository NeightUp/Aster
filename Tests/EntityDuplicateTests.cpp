#include "Aster/Audio/AudioSourceComponent.h"
#include "Aster/Editor/SceneDocument.h"
#include "Aster/Physics/PhysicsComponents.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/DirectionalLightComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/ScriptComponent.h"
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>

namespace
{
	using Json = nlohmann::json;
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Entity duplication check failed at line " + std::to_string(location.line()));
	}
	template <typename Function>
	void Reject(Function&& function)
	{
		try
		{
			function();
		}
		catch (const std::logic_error&)
		{
			return;
		}
		throw std::runtime_error("Expected duplication rejection");
	}
}

int main()
{
	try
	{
		Aster::Scene source;
		const auto origin = source.CreateEntity("Copy-\xC3\xA9-\xE4\xB8\xAD\xE6\x96\x87");
		source.AddComponent<Aster::TransformComponent>(origin).Position = {1, 2, 3};
		source.AddComponent<Aster::CameraComponent>(origin);
		source.AddComponent<Aster::MeshRendererComponent>(origin).AssetPath = "Models/Test.glb";
		source.AddComponent<Aster::DirectionalLightComponent>(origin).Intensity = 2;
		source.AddComponent<Aster::RigidBodyComponent>(origin);
		source.AddComponent<Aster::ColliderComponent>(origin);
		source.AddComponent<Aster::ScriptComponent>(origin).Asset = "Scripts/Test.lua";
		source.AddComponent<Aster::AudioSourceComponent>(origin).Asset = "Sounds/Test.wav";
		const auto id = source.GetUUID(origin);
		const auto baseline = Aster::SceneSerializer::Serialize(source);
		Aster::SceneDocument document;
		document.Load(baseline);
		const auto originalRevision = document.GetRevision();
		const auto originalHandle = document.GetScene().FindEntity(id);
		const auto created = document.DuplicateEntity(id);
		Check(created != id && !created.IsNil() && document.GetRevision() != originalRevision);
		Check(!document.GetScene().IsAlive(originalHandle) && source.IsAlive(origin));
		const auto copy = document.Save();
		const auto records = Json::parse(copy).at("entities");
		Check(records.size() == 2 && records[0] == Json::parse(baseline).at("entities")[0]);
		Check(records[1]["id"] == created.ToString() && records[1]["components"] == records[0]["components"]);
		Check(records[1]["components"].size() == 9);
		Check(document.Undo() && document.Save() == baseline && !document.CanUndo());
		Check(document.Redo() && document.Save() == copy && !document.CanRedo());
		Check(document.Undo());
		const auto beforeFailure = document.GetRevision();
		Reject([&] { document.DuplicateEntity(Aster::UUID::Generate()); });
		Reject([&] { document.DuplicateEntity(Aster::UUID{}); });
		Check(document.Save() == baseline && document.GetRevision() == beforeFailure && document.CanRedo());
		document.BeginTransaction();
		Reject([&] { document.DuplicateEntity(id); });
		Check(document.Save() == baseline && document.GetRevision() == beforeFailure && document.CanRedo());
		Check(!document.CommitTransaction());
		const auto branched = document.DuplicateEntity(id);
		Check(branched != created && !document.CanRedo());
		Check(document.Undo() && document.Save() == baseline);

		// A componentless entity stays componentless, including no implicit tag.
		Aster::Scene empty;
		const auto emptyEntity = empty.CreateEntity();
		empty.RemoveComponent<Aster::TagComponent>(emptyEntity);
		document.Load(Aster::SceneSerializer::Serialize(empty));
		const auto emptyCopy = document.DuplicateEntity(empty.GetUUID(emptyEntity));
		Check(document.GetScene().GetComponentTypes(document.GetScene().FindEntity(emptyCopy)).empty());

		// Singletons must be rejected as a whole, without dropping their components.
		for (const auto& component :
			 Json::array({Json{{"Environment", {{"asset", "Sky.hdr"}, {"intensity", 1}, {"rotation", 0}}}},
						  Json{{"RenderSettings",
								{{"exposure", 0},
								 {"shadows", true},
								 {"ambientOcclusion",
								  {{"enabled", true}, {"radius", 0.5}, {"bias", 0.025}, {"strength", 1}}}}}}}))
		{
			auto singleton = Json::parse(baseline);
			singleton["entities"][0]["components"].update(component);
			document.Load(singleton.dump());
			const auto before = document.Save();
			const auto revision = document.GetRevision();
			Reject([&] { document.DuplicateEntity(id); });
			Check(document.Save() == before && document.GetRevision() == revision && !document.CanUndo());
		}
		for (int index = 0; index < 3; ++index)
		{
			const auto light = source.CreateEntity();
			source.AddComponent<Aster::TransformComponent>(light);
			source.AddComponent<Aster::DirectionalLightComponent>(light);
		}
		document.Load(Aster::SceneSerializer::Serialize(source));
		const auto fourLights = document.Save();
		const auto lightRevision = document.GetRevision();
		Reject([&] { document.DuplicateEntity(id); });
		Check(document.Save() == fourLights && document.GetRevision() == lightRevision && !document.CanUndo());
		{
			Aster::Scene full;
			std::cout << "Maximum-count fixture: creating entities\n" << std::flush;
			Aster::UUID first;
			for (size_t index = 0; index < Aster::SceneSerializer::MaxEntities; ++index)
			{
				const auto entity = full.CreateEntity();
				full.RemoveComponent<Aster::TagComponent>(entity);
				if (!index)
					first = full.GetUUID(entity);
			}
			std::cout << "Maximum-count fixture: serializing\n" << std::flush;
			const auto fullSnapshot = Aster::SceneSerializer::Serialize(full);
			std::cout << "Maximum-count fixture: loading document\n" << std::flush;
			document.Load(fullSnapshot);
			std::cout << "Maximum-count fixture: rejecting copy\n" << std::flush;
			const auto fullRevision = document.GetRevision();
			Reject([&] { document.DuplicateEntity(first); });
			Check(document.GetRevision() == fullRevision && document.Save() == fullSnapshot && !document.CanUndo());
		}
		std::cout << "Entity copy fields, identities, history, ownership, absence and combined budgets passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
