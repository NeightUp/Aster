#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/EditorSceneSnapshot.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/ScriptComponent.h"
#include <fstream>
#include <iostream>
#include <source_location>

namespace
{
	using Json = nlohmann::json;
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Editor snapshot check failed at line " + std::to_string(location.line()));
	}
	template <typename Function>
	void Reject(Function&& function)
	{
		try
		{
			function();
		}
		catch (const std::exception&)
		{
			return;
		}
		throw std::runtime_error("Expected snapshot operation rejection");
	}
	void Consistent(const Aster::SceneDocument& document)
	{
		Check(document.GetSnapshot() == document.Save());
		Check(document.GetSnapshot() == Aster::SceneSerializer::Serialize(document.GetScene()));
	}
	std::string Rename(std::string name)
	{
		return Json{
			{"format", "aster.commands"},
			{"version", 1},
			{"patch", {{{"op", "replace"}, {"path", "/entities/0/components/Tag/name"}, {"value", std::move(name)}}}}}
			.dump();
	}
	void Write(const std::filesystem::path& path, std::string_view text)
	{
		std::ofstream output(path, std::ios::binary);
		output << text;
		output.close();
		Check(static_cast<bool>(output));
	}
}

int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		Check(arguments.size() == 2);
		const auto root =
			std::filesystem::absolute(Aster::PathFromUTF8(arguments[1])) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root);
		Write(root / "Tick.lua", "local n=0; return {OnUpdate=function(self) n=n+1; self:SetName(tostring(n)) end}");
		Write(root / "Fault.lua",
			  "return {OnUpdate=function(self) self:SetName('Before fault'); error('snapshot fault') end}");
		Aster::Scene source;
		const auto entity = source.CreateEntity("Authored");
		source.AddComponent<Aster::TransformComponent>(entity);
		source.AddComponent<Aster::ScriptComponent>(entity).Asset = "Tick.lua";
		const auto original = Aster::SceneSerializer::Serialize(source);
		Aster::SceneDocument document;
		Consistent(document);
		document.Load(Json::parse(original).dump()); // Cache canonical text, not the compact input.
		Consistent(document);
		Check(document.GetSnapshot() == original);
		const auto* stable = document.GetSnapshot().data();
		auto owned = document.Save();
		owned[0] = '!';
		Check(document.GetSnapshot() == original && document.GetSnapshot().data() == stable);
		Check(!document.Apply(Rename("Authored")) && document.GetSnapshot().data() == stable);
		const auto initialRevision = document.GetRevision();
		Reject([&] { document.Load("{}"); });
		Reject([&] { document.Apply("{}"); });
		Check(document.GetSnapshot() == original && document.GetRevision() == initialRevision);
		Check(document.Apply(Rename("Changed")));
		Consistent(document);
		const auto changed = document.Save();
		Check(document.Undo() && document.GetSnapshot() == original);
		Consistent(document);
		Check(document.Redo() && document.GetSnapshot() == changed);
		Consistent(document);
		document.BeginTransaction();
		Check(document.Apply(Rename("Preview")));
		Consistent(document);
		Check(document.CancelTransaction() && document.GetSnapshot() == changed);
		Consistent(document);
		document.BeginTransaction();
		Check(document.Apply(Rename("Committed")) && document.CommitTransaction());
		Consistent(document);
		Check(document.Undo() && document.GetSnapshot() == changed);
		const auto duplicate = document.DuplicateEntity(source.GetUUID(entity));
		Consistent(document);
		Check(document.GetScene().IsAlive(document.GetScene().FindEntity(duplicate)));
		Check(document.Undo() && document.GetSnapshot() == changed);
		Consistent(document);

		// A compact input can fit the byte bound while its canonical form does not.
		// Reject before replacing the document/cache/history, rather than failing a later Save.
		auto oversized = Json::parse(original);
		oversized["entities"][0]["components"]["Tag"]["name"] = "";
		const auto overhead = oversized.dump().size();
		oversized["entities"][0]["components"]["Tag"]["name"] =
			std::string(Aster::SceneSerializer::MaxDocumentBytes - overhead, 'x');
		const auto compact = oversized.dump();
		Check(compact.size() == Aster::SceneSerializer::MaxDocumentBytes);
		const auto beforeOversized = document.GetRevision();
		Reject([&] { document.Load(compact); });
		Check(document.GetSnapshot() == changed && document.GetRevision() == beforeOversized && document.CanRedo());
		Consistent(document);
		Aster::SceneDocument moved = std::move(document);
		Check(moved.GetSnapshot() == changed);
		Consistent(moved);
		document = std::move(moved);
		Consistent(document);

		document.Load(original);
		Aster::PlaySession play;
		Aster::EditorSceneSnapshot cache;
		const auto& first = cache.Refresh(document, play);
		Check(first.Text == original && first.Document == Json::parse(original));
		const auto* cachedText = first.Text.data();
		for (int repeat = 0; repeat < 5; ++repeat)
			Check(cache.Refresh(document, play).Text.data() == cachedText);
		Check(document.Apply(Rename("New edit")));
		Check(cache.Refresh(document, play).Document["entities"][0]["components"]["Tag"]["name"] == "New edit");
		Check(document.Undo() && cache.Refresh(document, play).Text == original);
		document.BeginTransaction();
		Check(document.Apply(Rename("Gesture preview")));
		Check(cache.Refresh(document, play).Document["entities"][0]["components"]["Tag"]["name"] == "Gesture preview");
		Check(document.CancelTransaction() && cache.Refresh(document, play).Text == original);
		play.Start(document, root);
		Check(cache.Refresh(document, play).Text == original);
		const auto runningRevision = play.GetRevision();
		Check(play.Advance(Aster::FixedStepClock::Delta).Steps == 1 && play.GetRevision() == runningRevision);
		Check(cache.Refresh(document, play).Document["entities"][0]["components"]["Tag"]["name"] == "1");
		play.SetPaused(true);
		cachedText = cache.Refresh(document, play).Text.data();
		Check(play.Advance(Aster::FixedStepClock::Delta).Steps == 0);
		Check(cache.Refresh(document, play).Text.data() == cachedText);
		play.Step();
		Check(cache.Refresh(document, play).Document["entities"][0]["components"]["Tag"]["name"] == "2");
		play.Stop();
		Check(cache.Refresh(document, play).Text == original && document.GetSnapshot() == original);
		source.GetComponent<Aster::ScriptComponent>(entity).Asset = "Fault.lua";
		document.Load(Aster::SceneSerializer::Serialize(source));
		play.Start(document, root);
		const auto beforeFault = cache.Refresh(document, play); // Owned copy survives later refreshes.
		const auto faultRevision = play.GetRevision();
		Reject([&] { play.Advance(Aster::FixedStepClock::Delta); });
		Check(play.GetTickCount() == 0 && play.GetRevision() != faultRevision);
		Check(cache.Refresh(document, play).Document["entities"][0]["components"]["Tag"]["name"] == "Before fault");
		play.Stop();
		Check(cache.Refresh(document, play).Document["entities"][0]["components"]["Tag"]["name"] == "Authored");
		Check(beforeFault.Document["entities"][0]["components"]["Tag"]["name"] == "Authored");
		Aster::EditorSceneSnapshot detached;
		const Aster::EditorSceneSnapshotData* detachedData = nullptr;
		{
			Aster::SceneDocument local;
			Aster::PlaySession localPlay;
			local.Load(original);
			detachedData = &detached.Refresh(local, localPlay);
		}
		Check(detachedData->Text == original && detachedData->Document == Json::parse(original));
		std::cout
			<< "Canonical document and visible-scene snapshots, history, play ticks, faults and ownership passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
