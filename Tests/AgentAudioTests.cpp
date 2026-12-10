#include "Aster/Editor/AgentController.h"
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>

namespace
{
	using Json = nlohmann::json;
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Agent audio check failed at line " + std::to_string(location.line()));
	}
}

int main()
{
	try
	{
		Aster::ProjectDocument project;
		std::string selection;
		const auto original = project.GetDocument().Save();
		const auto revision = project.GetDocument().GetRevision().ToString();
		auto playRevision = Aster::UUID::Generate().ToString();
		bool audible = false;
		int starts = 0;
		auto status = [&]
		{ return Json{{"playRevision", playRevision}, {"audioOutput", audible ? "device" : "offline"}}.dump(); };
		Aster::AgentActions actions;
		actions.IsPlaying = [] { return false; };
		actions.PlayAction = [&](std::string_view) { return status(); };
		actions.StartPlayWithAudio = [&](bool requested)
		{
			++starts;
			audible = requested;
			playRevision = Aster::UUID::Generate().ToString();
			return status();
		};
		Aster::AgentController controller(project, selection, std::move(actions));
		auto call = [&](Json extra = Json::object(), std::string_view method = "play.start")
		{
			Json params{{"expectedRevision", revision}, {"expectedPlayRevision", playRevision}};
			params.update(extra);
			return Json::parse(controller.Execute(
				Json{{"version", 1}, {"id", "audio"}, {"method", method}, {"params", params}}.dump()));
		};
		Check(call()["result"]["audioOutput"] == "offline" && starts == 1 && !audible);
		Check(call({{"audible", true}})["result"]["audioOutput"] == "device" && starts == 2 && audible);
		Check(call()["result"]["audioOutput"] == "offline" && starts == 3 && !audible);
		Check(call({{"audible", false}})["ok"] == true && starts == 4 && !audible);
		for (const auto& invalid : Json::array({1, "true", nullptr, Json::array()}))
			Check(call({{"audible", invalid}})["error"]["code"] == "invalid_params");
		Check(call({{"audible", true}}, "play.pause")["error"]["code"] == "invalid_params");
		Check(call({{"audible", true}, {"expectedRevision", Aster::UUID::Generate().ToString()}})["error"]["code"] ==
			  "stale_revision");
		Check(
			call({{"audible", true}, {"expectedPlayRevision", Aster::UUID::Generate().ToString()}})["error"]["code"] ==
			"stale_play_revision");
		project.GetDocument().BeginTransaction();
		Check(call({{"audible", true}})["error"]["code"] == "busy");
		Check(!project.GetDocument().CommitTransaction());
		Check(starts == 4 && project.GetDocument().Save() == original &&
			  project.GetDocument().GetRevision().ToString() == revision);
		int legacyStarts = 0;
		Aster::AgentActions legacy;
		legacy.IsPlaying = [] { return false; };
		legacy.PlayAction = [&](std::string_view action)
		{
			if (action == "start")
				++legacyStarts;
			return status();
		};
		Aster::AgentController legacyController(project, selection, std::move(legacy));
		auto legacyCall = [&](bool requested)
		{
			return Json::parse(legacyController.Execute(
				Json{{"version", 1},
					 {"id", "legacy"},
					 {"method", "play.start"},
					 {"params",
					  {{"expectedRevision", revision}, {"expectedPlayRevision", playRevision}, {"audible", requested}}}}
					.dump()));
		};
		Check(legacyCall(true)["error"]["code"] == "unavailable" && legacyStarts == 0);
		Check(legacyCall(false)["ok"] == true && legacyStarts == 1);
		Aster::AgentActions invalid;
		invalid.StartPlayWithAudio = [](bool) { return "{}"; };
		bool rejected = false;
		try
		{
			Aster::AgentController bad(project, selection, std::move(invalid));
		}
		catch (const std::invalid_argument&)
		{
			rejected = true;
		}
		Check(rejected);
		std::cout << "Agent audio opt-in, silent defaults, validation, adapter lifetime and revisions passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
