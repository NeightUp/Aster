#include "Aster/Editor/SceneDocument.h"

#include <nlohmann/json.hpp>

#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>

namespace
{

	using Json = nlohmann::json;

	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Editor document check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected scene command rejection");
	}

	std::string Packet(Json patch)
	{
		return Json({{"format", "aster.commands"}, {"version", 1}, {"patch", std::move(patch)}}).dump();
	}

	std::string Rename(std::string name)
	{
		return Packet(Json::array(
			{{{"op", "replace"}, {"path", "/entities/0/components/Tag/name"}, {"value", std::move(name)}}}));
	}

}

int main()
{
	try
	{
		Aster::Scene source;
		auto entity = source.CreateEntity("Original");
		auto id = source.GetUUID(entity);
		auto original = Aster::SceneSerializer::Serialize(source);
		Aster::SceneDocument document;
		Check(!document.CanUndo() && !document.CanRedo());
		Check(!document.Undo() && !document.Redo());
		document.Load(original);
		auto stale = document.GetScene().FindEntity(id);
		Check(document.Apply(Rename("Changed")));
		Check(!document.GetScene().IsAlive(stale));
		auto current = document.GetScene().FindEntity(id);
		Check(document.GetScene().GetComponent<Aster::TagComponent>(current).Tag == "Changed");
		Check(document.CanUndo() && !document.CanRedo());
		auto changed = document.Save();
		Check(!document.Apply(Rename("Changed")));
		Check(document.Undo() && document.Save() == original);
		Check(!document.Apply(Packet(Json::array())) && document.CanRedo());
		Check(document.Redo() && document.Save() == changed);
		Check(document.Undo());
		Check(document.Apply(Rename("Branch")) && !document.CanRedo());
		auto branch = document.Save();
		auto invalidBatch = Packet(
			Json::array({{{"op", "replace"}, {"path", "/entities/0/components/Tag/name"}, {"value", "Must roll back"}},
						 {{"op", "add"}, {"path", "/entities/0/components/Unknown"}, {"value", Json::object()}}}));
		Reject([&] { document.Apply(invalidBatch); });
		Check(document.Save() == branch && document.CanUndo());
		Reject(
			[&]
			{
				document.Apply(Packet(Json::array(
					{{{"op", "test"}, {"path", "/entities/0/components/Tag/name"}, {"value", "Wrong precondition"}}})));
			});
		Check(document.Save() == branch);
		Reject([&] { document.Load("{}"); });
		Check(document.Save() == branch && document.CanUndo());
		for (auto text : {"", "[]", "{}", "{\"format\":\"aster.commands\",\"version\":1,\"version\":1,\"patch\":[]}"})
			Reject([&] { document.Apply(text); });
		auto badVersion = Json::parse(Packet(Json::array()));
		badVersion["version"] = 1.0;
		Reject([&] { document.Apply(badVersion.dump()); });
		document.Load(original);
		Check(!document.CanUndo() && !document.CanRedo());
		for (int index = 1; index <= 70; ++index)
			Check(document.Apply(Rename(std::to_string(index))));
		int undos = 0;
		while (document.Undo())
			++undos;
		Check(undos == 64);
		current = document.GetScene().FindEntity(id);
		Check(document.GetScene().GetComponent<Aster::TagComponent>(current).Tag == "6");
		int redos = 0;
		while (document.Redo())
			++redos;
		Check(redos == 64);
		current = document.GetScene().FindEntity(id);
		Check(document.GetScene().GetComponent<Aster::TagComponent>(current).Tag == "70");
		document.Load(original);
		Check(!document.CommitTransaction() && !document.CancelTransaction());
		document.BeginTransaction();
		for (int index = 0; index < 80; ++index)
			document.Apply(Rename("Gesture" + std::to_string(index)));
		Check(document.IsTransactionActive() && !document.CanUndo());
		Check(document.CommitTransaction() && !document.IsTransactionActive());
		const auto gesture = document.Save();
		Check(document.Undo() && document.Save() == original && !document.CanUndo());
		Check(document.Redo() && document.Save() == gesture);
		Check(document.Undo());
		document.BeginTransaction();
		document.Apply(Rename("Preview"));
		Reject([&] { document.Apply(invalidBatch); });
		Check(document.Save() != original && document.IsTransactionActive());
		Check(document.CancelTransaction() && document.Save() == original && document.CanRedo());
		Check(document.Redo() && document.Save() == gesture);
		Check(document.Undo());
		document.BeginTransaction();
		document.Apply(Rename("Temporary"));
		document.Apply(Rename("Original"));
		Check(!document.CommitTransaction() && document.CanRedo());
		document.BeginTransaction();
		auto rejectsDuringTransaction = [&](auto&& function)
		{
			bool rejected = false;
			try
			{
				function();
			}
			catch (const std::logic_error&)
			{
				rejected = true;
			}
			Check(rejected && document.IsTransactionActive());
		};
		rejectsDuringTransaction([&] { document.BeginTransaction(); });
		rejectsDuringTransaction([&] { document.Undo(); });
		rejectsDuringTransaction([&] { document.Redo(); });
		rejectsDuringTransaction([&] { document.Load(original); });
		Check(document.CancelTransaction());
		document.Load(original);
		const auto cameraPatch = Packet(Json::array({{{"op", "add"},
													  {"path", "/entities/0/components/Camera"},
													  {"value", {{"verticalFov", 1}, {"near", 0.25}, {"far", 250}}}}}));
		Check(document.Apply(cameraPatch));
		const auto cameraSnapshot = document.Save();
		const auto cameraRevision = document.GetRevision();
		for (const auto& invalid : {Json{{"verticalFov", 0}, {"near", 0.25}, {"far", 250}},
									Json{{"verticalFov", 1}, {"near", -1}, {"far", 250}},
									Json{{"verticalFov", 1}, {"near", 0.25}, {"far", 0.25}}})
		{
			Reject(
				[&]
				{
					document.Apply(Packet(
						Json::array({{{"op", "add"}, {"path", "/entities/0/components/Camera"}, {"value", invalid}}})));
				});
			Check(document.Save() == cameraSnapshot && document.GetRevision() == cameraRevision);
		}
		Check(document.Undo() && document.Save() == original);
		Check(document.Redo() && document.Save() == cameraSnapshot);
		Check(document.Apply(Packet(Json::array({{{"op", "remove"}, {"path", "/entities/0/components/Camera"}},
												 {{"op", "remove"}, {"path", "/entities/0/components/Tag"}}}))));
		Check(document.GetScene().GetComponentTypes(document.GetScene().FindEntity(id)).empty());
		Check(document.Undo() && document.Save() == cameraSnapshot);
		const Json pose = {{"position", {1, 2, 3}}, {"rotation", {1, 0, 0, 0}}, {"scale", {1, 1, 1}}};
		Check(document.Apply(
			Packet(Json::array({{{"op", "add"}, {"path", "/entities/0/components/Transform"}, {"value", pose}}}))));
		const auto transformed = document.Save();
		Check(document.Apply(Packet(Json::array({{{"op", "remove"}, {"path", "/entities/0/components/Transform"}}}))));
		Check(document.Save() == cameraSnapshot);
		Check(document.Undo() && document.Save() == transformed);
		std::cout << "Atomic scene commands, UUID selection, undo/redo, branch history and history limits passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
