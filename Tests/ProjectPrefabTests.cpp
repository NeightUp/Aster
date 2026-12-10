#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/ProjectDocument.h"
#include "Aster/Scene/EnvironmentComponent.h"
#include "Aster/Scene/Prefab.h"
#include "Aster/Scene/TransformComponent.h"
#include <fstream>
#include <iostream>
#include <limits>
#include <source_location>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Project prefab check failed at line " + std::to_string(location.line()));
	}
	template <typename Function>
	void Reject(Function&& function, std::source_location location = std::source_location::current())
	{
		try
		{
			function();
		}
		catch (const std::exception&)
		{
			return;
		}
		throw std::runtime_error("Expected prefab authoring rejection at line " + std::to_string(location.line()));
	}
	void Write(const std::filesystem::path& path, std::string_view text)
	{
		std::ofstream stream(path, std::ios::binary | std::ios::trunc);
		stream << text;
		stream.close();
		Check(static_cast<bool>(stream));
	}
}

int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		if (arguments.size() != 2)
			throw std::invalid_argument("Expected scratch directory");
		const auto root = Aster::PathFromUTF8(arguments[1]) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root);
		Aster::ProjectDocument project;
		Reject([&] { project.InstantiatePrefab("Absent.json"); });
		project.Create(root / Aster::PathFromUTF8("Project-\xC3\xA9"), "Prefab project");
		std::filesystem::create_directories(project.GetRoot() / "Prefabs");
		Aster::Scene prefab;
		const auto first = prefab.CreateEntity("First");
		prefab.AddComponent<Aster::TransformComponent>(first).Position = {1, 2, 3};
		const auto second = prefab.CreateEntity("Second");
		const auto asset = "Prefabs/Pair-\xC3\xA9.json";
		const auto sourceBytes = Aster::SceneSerializer::Serialize(prefab);
		Write(project.GetRoot() / Aster::PathFromUTF8(asset), sourceBytes);
		auto& document = project.GetDocument();
		const auto baseline = document.Save();
		const auto baselineRevision = document.GetRevision();
		const auto cameraHandle = document.GetScene().GetEntities().front();
		const auto cameraID = document.GetScene().GetUUID(cameraHandle);
		const auto created = project.InstantiatePrefab(asset, {4, 0, -1});
		Check(created.size() == 2 && created[0] != created[1] && created[0] != prefab.GetUUID(first) &&
			  created[1] != prefab.GetUUID(second) && document.GetRevision() != baselineRevision);
		Check(document.GetScene().GetEntityCount() == 3 && !document.GetScene().IsAlive(cameraHandle) &&
			  document.GetScene().IsAlive(document.GetScene().FindEntity(cameraID)));
		for (size_t index = 0; index < created.size(); ++index)
		{
			const auto entity = document.GetScene().FindEntity(created[index]);
			Check(document.GetScene().GetComponent<Aster::TagComponent>(entity).Tag == (index ? "Second" : "First"));
			Check(document.GetScene().GetComponent<Aster::TransformComponent>(entity).Position ==
				  (index ? glm::vec3(4, 0, -1) : glm::vec3(5, 2, 2)));
		}
		const auto inserted = document.Save();
		Check(project.IsModified() && document.Undo() && document.Save() == baseline && !document.CanUndo());
		Check(!project.IsModified() && document.Redo() && document.Save() == inserted);
		const auto repeated = project.InstantiatePrefab(asset);
		Check(repeated.size() == 2 && repeated[0] != created[0] && repeated[1] != created[1]);
		Check(document.GetScene().GetEntityCount() == 5);
		Check(document.Undo() && document.Save() == inserted);
		const auto unchangedRevision = document.GetRevision();
		Write(project.GetRoot() / "Empty.json", Aster::SceneSerializer::Serialize(Aster::Scene{}));
		Check(project.InstantiatePrefab("Empty.json").empty() && document.Save() == inserted &&
			  document.GetRevision() == unchangedRevision && document.CanRedo());
		Write(project.GetRoot() / "Malformed.json", "{bad");
		for (const auto* invalid :
			 {"Absent.json", "Malformed.json", "Prefabs", "../Pair.json", "/Absolute.json", "C:/Other.json"})
			Reject([&] { project.InstantiatePrefab(invalid); });
		Reject([&] { project.InstantiatePrefab(asset, {std::numeric_limits<float>::quiet_NaN(), 0, 0}); });
		Reject([&] { project.InstantiatePrefab(asset, {std::numeric_limits<float>::infinity(), 0, 0}); });
		Aster::Scene overflow;
		overflow.AddComponent<Aster::TransformComponent>(overflow.CreateEntity()).Position.x =
			std::numeric_limits<float>::max();
		Write(project.GetRoot() / "Overflow.json", Aster::SceneSerializer::Serialize(overflow));
		Reject([&] { project.InstantiatePrefab("Overflow.json", {std::numeric_limits<float>::max(), 0, 0}); });
		document.BeginTransaction();
		Reject([&] { project.InstantiatePrefab(asset); });
		Check(!document.CommitTransaction());
		Check(document.Save() == inserted && document.GetRevision() == unchangedRevision && document.CanRedo());
		Aster::Scene environment;
		environment.AddComponent<Aster::EnvironmentComponent>(environment.CreateEntity("Environment"), "Studio.hdr");
		Write(project.GetRoot() / "Environment.json", Aster::SceneSerializer::Serialize(environment));
		project.InstantiatePrefab("Environment.json");
		const auto withEnvironment = document.Save();
		const auto environmentRevision = document.GetRevision();
		Reject([&] { project.InstantiatePrefab("Environment.json"); });
		Check(document.Save() == withEnvironment && document.GetRevision() == environmentRevision);
		Aster::Scene maximum;
		for (size_t index = 0; index < Aster::MaxPrefabEntities; ++index)
			maximum.CreateEntity();
		Write(project.GetRoot() / "Maximum.json", Aster::SceneSerializer::Serialize(maximum));
		const auto countBefore = document.GetScene().GetEntityCount();
		const auto large = project.InstantiatePrefab("Maximum.json");
		Check(large.size() == Aster::MaxPrefabEntities &&
			  document.GetScene().GetEntityCount() == countBefore + large.size());
		Check(document.Undo() && document.Save() == withEnvironment);
		Check(document.Redo() && document.GetScene().IsAlive(document.GetScene().FindEntity(large.back())));
		maximum.CreateEntity();
		Write(project.GetRoot() / "Excessive.json", Aster::SceneSerializer::Serialize(maximum));
		const auto beforeExcessive = document.Save();
		const auto beforeExcessiveRevision = document.GetRevision();
		Reject([&] { project.InstantiatePrefab("Excessive.json"); });
		Check(document.Save() == beforeExcessive && document.GetRevision() == beforeExcessiveRevision);
		Check(Aster::SceneSerializer::Serialize(*Aster::LoadPrefab(project.GetRoot(), asset)) == sourceBytes);
		std::cout << "Prefab authoring UUIDs, offsets, atomic history, limits and source preservation passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
