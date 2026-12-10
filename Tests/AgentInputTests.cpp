#include "Aster/Editor/AgentController.h"
#include <algorithm>
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>

namespace
{
	using Json = nlohmann::json;
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Agent input check failed at line " + std::to_string(location.line()));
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
		std::string state = "paused";
		int steps = 0;
		Aster::InputState observed;
		Aster::AgentActions actions;
		actions.IsPlaying = [&] { return state != "stopped"; };
		actions.PlayAction = [&](std::string_view)
		{ return Json{{"state", state}, {"playRevision", playRevision}}.dump(); };
		actions.StepPlayInput = [&](const Aster::InputState& input)
		{
			observed = input;
			++steps;
			playRevision = Aster::UUID::Generate().ToString();
			return Json{{"state", state}, {"playRevision", playRevision}, {"ticks", steps}, {"revision", revision}}
				.dump();
		};
		Aster::AgentController controller(project, selection, std::move(actions));
		auto call = [&](Json input = Json::object(), std::string expectedPlay = {}, std::string expectedDocument = {})
		{
			return Json::parse(controller.Execute(Json{
				{"version", 1},
				{"id", "input"},
				{"method", "play.input_step"},
				{"params",
				 {{"expectedRevision", expectedDocument.empty() ? revision : expectedDocument},
				  {"expectedPlayRevision", expectedPlay.empty() ? playRevision : expectedPlay},
				  {"input", std::move(input)}}}}.dump()));
		};
		const auto capabilities = Json::parse(controller.Execute(
			R"({"version":1,"id":"status","method":"editor.status","params":{}})"))["result"]["methods"];
		Check(std::find(capabilities.begin(), capabilities.end(), Json("play.input_step")) != capabilities.end());
		const auto firstRevision = playRevision;
		Check(call()["ok"] == true && steps == 1 && observed.IsFocused() && playRevision != firstRevision);
		Check(!observed.IsKeyDown(Aster::Key::Space) && observed.GetScroll() == glm::dvec2(0));
		Check(call(Json::object(), firstRevision)["error"]["code"] == "stale_play_revision" && steps == 1);
		Check(call(Json::object(), {}, Aster::UUID::Generate().ToString())["error"]["code"] == "stale_revision");
		Check(call(Json::object(), "malformed")["error"]["code"] == "invalid_params");
		Check(call({{"heldKeys", {"A", "Space"}},
					{"heldMouse", {"Right"}},
					{"keys",
					 {{{"name", "D"}, {"down", true}},
					  {{"name", "D"}, {"down", false}},
					  {{"name", "Space"}, {"down", false}}}},
					{"mouse",
					 {{{"name", "Right"}, {"down", false}},
					  {{"name", "Left"}, {"down", true}},
					  {{"name", "Left"}, {"down", false}}}},
					{"cursor", {-123, 4}},
					{"scroll", {10000, -10000}}})["ok"] == true);
		Check(observed.IsKeyDown(Aster::Key::A) && !observed.WasKeyPressed(Aster::Key::A));
		Check(!observed.IsKeyDown(Aster::Key::D) && observed.WasKeyPressed(Aster::Key::D) &&
			  observed.WasKeyReleased(Aster::Key::D));
		Check(!observed.IsKeyDown(Aster::Key::Space) && !observed.WasKeyPressed(Aster::Key::Space) &&
			  observed.WasKeyReleased(Aster::Key::Space));
		Check(observed.WasMouseReleased(Aster::MouseButton::Right) &&
			  observed.WasMousePressed(Aster::MouseButton::Left) &&
			  observed.WasMouseReleased(Aster::MouseButton::Left) && !observed.IsMouseDown(Aster::MouseButton::Left));
		Check(observed.GetCursorPosition() == glm::dvec2(-123, 4) && observed.GetScroll() == glm::dvec2(10000, -10000));
		Check(call({{"heldKeys", {"Space"}}, {"scroll", {1, 2}}, {"focused", false}})["ok"] == true);
		Check(!observed.IsFocused() && !observed.IsKeyDown(Aster::Key::Space) &&
			  observed.WasKeyReleased(Aster::Key::Space) && observed.GetScroll() == glm::dvec2(0));
		auto maximum = Json{{"heldKeys", Json::array()},
							{"heldMouse", Json::array()},
							{"keys", Json::array()},
							{"mouse", Json::array()}};
		for (int index = 0; index < static_cast<int>(Aster::Key::Count); ++index)
			maximum["heldKeys"].push_back(Aster::GetKeyName(static_cast<Aster::Key>(index)));
		for (int index = 0; index < static_cast<int>(Aster::MouseButton::Count); ++index)
			maximum["heldMouse"].push_back(Aster::GetMouseButtonName(static_cast<Aster::MouseButton>(index)));
		for (int index = 0; index < 128; ++index)
			maximum["keys"].push_back({{"name", "A"}, {"down", index % 2 == 0}});
		for (int index = 0; index < 32; ++index)
			maximum["mouse"].push_back({{"name", "Left"}, {"down", index % 2 == 0}});
		Check(call(maximum)["ok"] == true);
		auto invalids = Json::array({nullptr,
									 Json::array(),
									 {{"unknown", 1}},
									 {{"focused", 1}},
									 {{"heldKeys", true}},
									 {{"heldKeys", {"A", "A"}}},
									 {{"heldKeys", {"Unknown"}}},
									 {{"heldMouse", {"Left", "Left"}}},
									 {{"heldMouse", {true}}},
									 {{"keys", {1}}},
									 {{"keys", {{{"name", "A"}}}}},
									 {{"keys", {{{"name", "A"}, {"down", 1}}}}},
									 {{"mouse", {{{"name", "Unknown"}, {"down", true}}}}},
									 {{"cursor", {1, 2, 3}}},
									 {{"cursor", {true, 1}}},
									 {{"cursor", {1000000001, 0}}},
									 {{"scroll", {10001, 0}}},
									 {{"scroll", {nullptr, 0}}}});
		auto excessive = maximum;
		excessive["keys"].push_back({{"name", "A"}, {"down", true}});
		invalids.push_back(excessive);
		excessive = maximum;
		excessive["mouse"].push_back({{"name", "Left"}, {"down", true}});
		invalids.push_back(excessive);
		const auto beforeInvalid = steps;
		for (const auto& invalid : invalids)
		{
			const auto response = call(invalid);
			if (response["error"]["code"] != "invalid_params")
				throw std::runtime_error("Unexpected input rejection for " + invalid.dump() + ": " + response.dump());
		}
		Check(steps == beforeInvalid);
		for (const auto* unavailableState : {"running", "stopped", "faulted"})
		{
			state = unavailableState;
			Check(call()["error"]["code"] == "busy");
		}
		state = "paused";
		project.GetDocument().BeginTransaction();
		Check(call()["error"]["code"] == "busy");
		Check(!project.GetDocument().CommitTransaction());
		Check(steps == beforeInvalid && project.GetDocument().Save() == original &&
			  project.GetDocument().GetRevision().ToString() == revision && !project.GetDocument().CanUndo());
		Aster::AgentController unavailable(project, selection);
		Check(Json::parse(unavailable.Execute(Json{
				  {"version", 1},
				  {"id", "none"},
				  {"method", "play.input_step"},
				  {"params",
				   {{"expectedRevision", revision}, {"expectedPlayRevision", playRevision}, {"input", Json::object()}}}}
												  .dump()))["error"]["code"] == "unavailable");
		Aster::AgentActions invalidActions;
		invalidActions.StepPlayInput = [](const Aster::InputState&) { return "{}"; };
		bool rejectedAdapter = false;
		try
		{
			Aster::AgentController invalid(project, selection, std::move(invalidActions));
		}
		catch (const std::invalid_argument&)
		{
			rejectedAdapter = true;
		}
		Check(rejectedAdapter);
		std::cout << "Agent input snapshots, events, limits, preconditions and document preservation passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
