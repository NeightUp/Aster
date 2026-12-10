#include "Aster/Editor/AgentController.h"
#include "Aster/Editor/ViewportImage.h"
#include "Aster/Scene/TransformComponent.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>

namespace
{
	using Json = nlohmann::json;
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Agent command check failed at line " + std::to_string(location.line()));
	}
	void Write(const std::filesystem::path& path, std::string_view bytes)
	{
		std::ofstream stream(path, std::ios::binary);
		stream << bytes;
		stream.close();
		if (!stream)
			throw std::runtime_error("Cannot write agent fixture");
	}
	Json Rename(std::string name)
	{
		return {{"format", "aster.commands"},
				{"version", 1},
				{"patch",
				 Json::array(
					 {{{"op", "replace"}, {"path", "/entities/0/components/Tag/name"}, {"value", std::move(name)}}})}};
	}
}

int main(int argc, char** argv)
{
	try
	{
		if (argc != 2)
			throw std::invalid_argument("Expected scratch directory");
		const auto root = std::filesystem::absolute(argv[1]) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root);
		Aster::Scene source;
		const auto entity = source.CreateEntity("Original");
		const auto id = source.GetUUID(entity);
		Write(root / "Scene.json", Aster::SceneSerializer::Serialize(source));
		Write(root / "Game.asterproject",
			  Json{{"format", "aster.project"}, {"version", 1}, {"name", "Agent test"}, {"startScene", "Scene.json"}}
				  .dump());
		Aster::ProjectDocument project;
		std::string selection;
		int frames = 0, reloads = 0;
		Aster::AgentController controller(project, selection, {[&] { ++frames; }, [&] { ++reloads; }});
		auto call = [&](std::string_view method, Json parameters = Json::object())
		{
			auto response = Json::parse(controller.Execute(
				Json{{"version", 1}, {"id", "test"}, {"method", method}, {"params", std::move(parameters)}}.dump()));
			Check(response["version"] == 1 && response["id"] == "test" && response["ok"].is_boolean());
			return response;
		};
		auto revision = [&] { return call("editor.status")["result"]["revision"].get<std::string>(); };
		const Json exportRecipe = {
			{"format", "aster.export"}, {"version", 1}, {"assets", Json::array()}, {"scenes", Json::array()}};
		Check(call("export.plan", {{"recipe", exportRecipe}})["error"]["code"] == "operation_failed");
		Check(call("scene.get")["result"]["scene"]["entities"].empty());
		Check(call("assets.list")["error"]["code"] == "operation_failed");
		const auto initialRevision = revision();
		Check(call("project.open", {{"expectedRevision", initialRevision},
									{"path", (root / "Game.asterproject").string()}})["ok"] == true);
		const auto loadedRevision = revision();
		const auto assets = call("assets.list");
		Check(assets["ok"] == true && assets["result"]["directory"] == "" && assets["result"]["entries"].size() == 2 &&
			  assets["result"]["skipped"] == 0 && assets["result"]["revision"] == loadedRevision);
		Check(call("assets.list", {{"directory", ".."}})["error"]["code"] == "invalid_params");
		Check(call("assets.list", {{"directory", 1}})["error"]["code"] == "invalid_params");
		Check(call("assets.list", {{"unexpected", true}})["error"]["code"] == "invalid_params");
		Check(call("editor.status")["result"]["project"]["startScene"] == "Scene.json");
		Check(project.GetProjectFile() == std::filesystem::canonical(root / "Game.asterproject"));
		Check(loadedRevision != initialRevision);
		const auto methods = call("editor.status")["result"]["methods"];
		Check(std::find(methods.begin(), methods.end(), Json("export.plan")) != methods.end());
		const auto preview = call("export.plan", {{"recipe", exportRecipe}});
		Check(preview["ok"] == true && preview["result"]["files"] == Json::array({"Scene.json"}) &&
			  preview["result"]["scenes"] == Json::array({"Scene.json"}) && preview["result"]["name"] == "Agent test" &&
			  preview["result"]["revision"] == loadedRevision);
		Check(preview["result"]["payloadBytes"] == std::filesystem::file_size(root / "Scene.json"));
		Check(revision() == loadedRevision && !project.IsModified() && !project.GetDocument().CanUndo());
		Check(call("export.plan")["error"]["code"] == "invalid_params");
		Check(call("export.plan", {{"recipe", "invalid"}})["error"]["code"] == "invalid_params");
		Check(call("export.plan", {{"recipe", Json::object()}})["error"]["code"] == "invalid_params");
		auto missingAsset = exportRecipe;
		missingAsset["assets"].push_back("Missing.bin");
		Check(call("export.plan", {{"recipe", missingAsset}})["ok"] == false && revision() == loadedRevision);
		Check(call("editor.select", {{"expectedRevision", loadedRevision}, {"entity", id.ToString()}})["ok"] == true &&
			  selection == id.ToString());
		Check(call("viewport.frame", {{"expectedRevision", loadedRevision}})["ok"] == true && frames == 1);
		Check(call("assets.reload", {{"expectedRevision", loadedRevision}})["ok"] == true && reloads == 1);
		Check(call("scene.apply", {{"expectedRevision", loadedRevision},
								   {"commands", Rename("Changed")}})["result"]["changed"] == true);
		const auto changedRevision = revision();
		Check(call("export.plan", {{"recipe", exportRecipe}})["error"]["code"] == "unsaved_changes");
		Check(changedRevision != loadedRevision);
		const auto changedScene = project.GetDocument().Save();
		Check(call("scene.apply", {{"expectedRevision", loadedRevision},
								   {"commands", Rename("Stale")}})["error"]["code"] == "stale_revision");
		Check(project.GetDocument().Save() == changedScene);
		Check(call("scene.apply", {{"expectedRevision", changedRevision},
								   {"commands", Rename("Changed")}})["result"]["changed"] == false &&
			  revision() == changedRevision);
		Check(call("scene.apply", {{"expectedRevision", changedRevision},
								   {"commands", Json::object()}})["error"]["code"] == "invalid_params" &&
			  revision() == changedRevision);
		Check(call("scene.undo", {{"expectedRevision", changedRevision}})["result"]["changed"] == true);
		Check(revision() != loadedRevision && revision() != changedRevision);
		Check(call("scene.redo", {{"expectedRevision", revision()}})["result"]["changed"] == true);
		Check(call("project.open", {{"expectedRevision", revision()},
									{"path", (root / "Game.asterproject").string()}})["error"]["code"] ==
			  "unsaved_changes");
		project.GetDocument().BeginTransaction();
		Check(call("editor.status")["result"]["busy"] == true);
		Check(call("scene.get")["result"]["busy"] == true);
		Check(call("export.plan", {{"recipe", exportRecipe}})["error"]["code"] == "busy");
		Check(call("scene.apply", {{"expectedRevision", revision()}, {"commands", Rename("Busy")}})["error"]["code"] ==
			  "busy");
		project.GetDocument().CancelTransaction();
		Check(call("project.save", {{"expectedRevision", revision()}})["ok"] == true && !project.IsModified());
		Aster::ProjectDocument reopened;
		reopened.Open(root / "Game.asterproject");
		Check(reopened.GetDocument().Save() == changedScene);
		Check(call("scene.apply", {{"expectedRevision", revision()}, {"commands", Rename("Discard me")}})["ok"] ==
			  true);
		Check(call("project.open", {{"expectedRevision", revision()},
									{"path", (root / "Game.asterproject").string()},
									{"discardChanges", true}})["ok"] == true &&
			  selection.empty());
		Check(project.GetDocument().Save() == changedScene);
		Check(call("editor.select", {{"expectedRevision", revision()},
									 {"entity", Aster::UUID::Generate().ToString()}})["error"]["code"] == "not_found");
		Check(call("unknown")["error"]["code"] == "unknown_method");
		Check(call("scene.get", {{"extra", true}})["error"]["code"] == "invalid_params");
		Check(call("scene.undo")["error"]["code"] == "invalid_params");
		Check(Json::parse(controller.Execute("{\"version\":1,\"version\":1}"))["error"]["code"] == "invalid_request");
		Check(Json::parse(controller.Execute("[]"))["ok"] == false);
		Write(root / "Scene.json", "external");
		const auto beforeConflict = revision();
		Check(call("project.save", {{"expectedRevision", beforeConflict}})["error"]["code"] == "operation_failed" &&
			  revision() == beforeConflict);
		const auto createdPath = root / "Created";
		Check(call("project.create", {{"expectedRevision", loadedRevision},
									  {"path", createdPath.string()},
									  {"name", "Created"}})["error"]["code"] == "stale_revision");
		Check(!std::filesystem::exists(createdPath));
		Check(call("project.create", {{"expectedRevision", revision()},
									  {"path", createdPath.string()}})["error"]["code"] == "invalid_params");
		project.GetDocument().BeginTransaction();
		Check(call("project.create", {{"expectedRevision", revision()},
									  {"path", createdPath.string()},
									  {"name", "Created"}})["error"]["code"] == "busy");
		project.GetDocument().CancelTransaction();
		selection = id.ToString();
		Check(call("project.create",
				   {{"expectedRevision", revision()}, {"path", createdPath.string()}, {"name", "Created"}})["ok"] ==
			  true);
		Check(selection.empty() && project.GetName() == "Created" && !project.IsModified());
		Check(project.GetProjectFile() == std::filesystem::canonical(createdPath / "Game.asterproject"));
		Check(call("scene.apply", {{"expectedRevision", revision()}, {"commands", Rename("Unsaved")}})["ok"] == true);
		const auto nextPath = root / "Next";
		Check(call("project.create", {{"expectedRevision", revision()},
									  {"path", nextPath.string()},
									  {"name", "Next"}})["error"]["code"] == "unsaved_changes");
		Check(!std::filesystem::exists(nextPath));
		Check(call("project.create", {{"expectedRevision", revision()},
									  {"path", nextPath.string()},
									  {"name", "Next"},
									  {"discardChanges", true}})["ok"] == true);
		Check(project.GetName() == "Next" && !project.IsModified());
		{
			const auto before = project.GetDocument().Save();
			Aster::Scene prefab;
			const auto origin = prefab.CreateEntity("Prefab source");
			prefab.AddComponent<Aster::TransformComponent>(origin).Position = {1, 2, 3};
			Write(project.GetRoot() / "Prefab.json", Aster::SceneSerializer::Serialize(prefab));
			const auto inserted =
				call("prefab.instantiate",
					 {{"expectedRevision", revision()}, {"asset", "Prefab.json"}, {"offset", {3, 0, 0}}});
			Check(inserted["ok"] == true && inserted["result"]["entities"].size() == 1);
			const auto copiedID = Aster::UUID::Parse(inserted["result"]["entities"][0].get<std::string>());
			Check(copiedID != prefab.GetUUID(origin) && selection == copiedID.ToString());
			Check(project.GetDocument()
					  .GetScene()
					  .GetComponent<Aster::TransformComponent>(project.GetDocument().GetScene().FindEntity(copiedID))
					  .Position == glm::vec3(4, 2, 3));
			Check(call("scene.undo", {{"expectedRevision", revision()}})["ok"] == true);
			Check(project.GetDocument().Save() == before && call("editor.status")["result"]["selection"].is_null());
			Check(call("scene.redo", {{"expectedRevision", revision()}})["ok"] == true);
			Check(project.GetDocument().GetScene().IsAlive(project.GetDocument().GetScene().FindEntity(copiedID)));
			Check(call("scene.undo", {{"expectedRevision", revision()}})["ok"] == true);
			const auto unchangedRevision = revision();
			Write(project.GetRoot() / "Empty.json", Aster::SceneSerializer::Serialize(Aster::Scene{}));
			const auto unchangedSelection = selection;
			const auto empty = call("prefab.instantiate", {{"expectedRevision", revision()}, {"asset", "Empty.json"}});
			Check(empty["ok"] == true && empty["result"]["entities"].empty() &&
				  empty["result"]["revision"] == unchangedRevision && selection == unchangedSelection);
			for (const auto& invalidOffset :
				 Json::array({Json::array({0, 0}), Json::array({true, 0, 0}), Json::array({1e300, 0, 0}), "offset"}))
				Check(call("prefab.instantiate", {{"expectedRevision", revision()},
												  {"asset", "Prefab.json"},
												  {"offset", invalidOffset}})["error"]["code"] == "invalid_params");
			Check(call("prefab.instantiate", {{"expectedRevision", revision()}, {"asset", true}})["error"]["code"] ==
				  "invalid_params");
			Check(call("prefab.instantiate", {{"expectedRevision", Aster::UUID::Generate().ToString()},
											  {"asset", "Prefab.json"}})["error"]["code"] == "stale_revision");
			project.GetDocument().BeginTransaction();
			Check(call("prefab.instantiate",
					   {{"expectedRevision", revision()}, {"asset", "Prefab.json"}})["error"]["code"] == "busy");
			Check(!project.GetDocument().CommitTransaction());
			Check(project.GetDocument().Save() == before && revision() == unchangedRevision &&
				  project.GetDocument().CanRedo());
		}
		{
			const auto before = project.GetDocument().Save();
			const auto sourceID =
				project.GetDocument().GetScene().GetUUID(project.GetDocument().GetScene().GetEntities()[0]).ToString();
			const auto beforeRevision = revision();
			const auto copied = call("entity.duplicate", {{"expectedRevision", beforeRevision}, {"entity", sourceID}});
			Check(copied["ok"] == true && copied["result"]["entity"] != sourceID &&
				  selection == copied["result"]["entity"].get<std::string>());
			const auto after = project.GetDocument().Save();
			const auto copiedID = copied["result"]["entity"].get<std::string>();
			Check(call("entity.duplicate", {{"expectedRevision", revision()}})["error"]["code"] == "invalid_params");
			Check(call("entity.duplicate", {{"expectedRevision", revision()},
											{"entity", sourceID},
											{"offset", {1, 0, 0}}})["error"]["code"] == "invalid_params");
			Check(call("entity.duplicate", {{"expectedRevision", beforeRevision},
											{"entity", sourceID}})["error"]["code"] == "stale_revision");
			for (const auto& invalid : Json::array({nullptr, false, 1, "not-a-uuid"}))
				Check(call("entity.duplicate", {{"expectedRevision", revision()},
												{"entity", invalid}})["error"]["code"] == "invalid_params");
			Check(call("entity.duplicate", {{"expectedRevision", revision()},
											{"entity", Aster::UUID::Generate().ToString()}})["error"]["code"] ==
				  "not_found");
			project.GetDocument().BeginTransaction();
			Check(call("entity.duplicate", {{"expectedRevision", revision()}, {"entity", sourceID}})["error"]["code"] ==
				  "busy");
			Check(!project.GetDocument().CommitTransaction());
			Check(project.GetDocument().Save() == after && selection == copiedID);
			Check(call("scene.undo", {{"expectedRevision", revision()}})["ok"] == true &&
				  project.GetDocument().Save() == before);
			Check(call("editor.status")["result"]["selection"].is_null());
			Check(call("scene.redo", {{"expectedRevision", revision()}})["ok"] == true &&
				  project.GetDocument().Save() == after);
			Check(call("editor.status")["result"]["selection"] == copiedID);
			Check(call("scene.undo", {{"expectedRevision", revision()}})["ok"] == true);
		}
		Check(call("viewport.status")["error"]["code"] == "unavailable");
		Check(call("viewport.capture")["error"]["code"] == "unavailable");
		Check(call("viewport.navigate", {{"expectedRevision", revision()}})["error"]["code"] == "unavailable");
		Check(call("viewport.camera", {{"expectedRevision", revision()}, {"mode", "scene"}})["error"]["code"] ==
			  "unavailable");
		{
			bool playing = false, available = false;
			std::string mode = "editor";
			int cameraCalls = 0;
			uint32_t capturedEdge = 0;
			int captures = 0;
			int navigations = 0;
			glm::vec2 lastOrbit(0), lastPan(0);
			float lastZoom = 0;
			Aster::AgentActions actions;
			actions.NavigateViewport = [&](glm::vec2 orbit, glm::vec2 pan, float zoom)
			{
				++navigations;
				lastOrbit = orbit;
				lastPan = pan;
				lastZoom = zoom;
				return Json{{"mode", mode}, {"active", available && mode == "scene" ? "scene" : "editor"}}.dump();
			};
			actions.CaptureViewport = [&](uint32_t maxEdge)
			{
				++captures;
				capturedEdge = maxEdge;
				return Aster::EncodeViewportImage({1, 1, {0, 1, 2, 255}});
			};
			actions.IsPlaying = [&] { return playing; };
			actions.PlayAction = [](std::string_view) { return "{}"; };
			actions.ViewportCameraAction = [&](std::string_view action)
			{
				++cameraCalls;
				if (action != "status")
					mode = action;
				return Json{{"mode", mode}, {"active", available && mode == "scene" ? "scene" : "editor"}}.dump();
			};
			Aster::AgentController viewportController(project, selection, std::move(actions));
			auto viewportCall = [&](std::string_view method, Json params = Json::object())
			{
				return Json::parse(viewportController.Execute(
					Json{{"version", 1}, {"id", "camera"}, {"method", method}, {"params", std::move(params)}}.dump()));
			};
			const auto before = project.GetDocument().Save();
			const auto beforeRevision = revision();
			const auto advertised = viewportCall("editor.status")["result"]["methods"];
			Check(std::find(advertised.begin(), advertised.end(), Json("viewport.navigate")) != advertised.end());
			Check(viewportCall("viewport.navigate", {{"expectedRevision", beforeRevision}})["ok"] == true);
			Check(lastOrbit == glm::vec2(0) && lastPan == glm::vec2(0) && lastZoom == 0);
			Check(viewportCall("viewport.navigate", {{"expectedRevision", beforeRevision},
													 {"orbit", {25, -10}},
													 {"pan", {3.5, -2}},
													 {"zoom", 0.5}})["ok"] == true);
			Check(lastOrbit == glm::vec2(25, -10) && lastPan == glm::vec2(3.5f, -2) && lastZoom == 0.5f);
			Check(viewportCall("viewport.navigate", {{"expectedRevision", beforeRevision},
													 {"orbit", {-10000, 10000}},
													 {"pan", {10000, -10000}},
													 {"zoom", -10}})["ok"] == true);
			const int navigationCount = navigations;
			for (const auto& invalid :
				 Json::array({nullptr, true, "1", Json::array(), Json::array({1}), Json::array({1, 2, 3}),
							  Json::array({false, 0}), Json::array({0, 10001}), Json::array({-10001, 0}),
							  Json::array({1e300, 0})}))
				for (const char* field : {"orbit", "pan"})
					Check(viewportCall("viewport.navigate", {{"expectedRevision", beforeRevision},
															 {field, invalid}})["error"]["code"] == "invalid_params");
			for (const auto& invalid : Json::array({nullptr, false, "0", Json::array({0}), -10.1, 10.1, 1e300}))
				Check(viewportCall("viewport.navigate", {{"expectedRevision", beforeRevision},
														 {"zoom", invalid}})["error"]["code"] == "invalid_params");
			Check(viewportCall("viewport.navigate", {{"expectedRevision", beforeRevision},
													 {"extra", 0}})["error"]["code"] == "invalid_params");
			Check(viewportCall("viewport.navigate", {{"expectedRevision", Aster::UUID::Generate().ToString()},
													 {"orbit", {1, 2}}})["error"]["code"] == "stale_revision");
			Check(navigations == navigationCount && project.GetDocument().Save() == before &&
				  revision() == beforeRevision);
			Check(std::find(advertised.begin(), advertised.end(), Json("viewport.capture")) != advertised.end());
			Check(viewportCall("viewport.capture")["result"]["data"] == "AAEC/w==" && capturedEdge == 1024);
			Check(viewportCall("viewport.capture", {{"maxEdge", 64}})["result"]["width"] == 1 && capturedEdge == 64);
			const auto captureCount = captures;
			for (const auto& invalid : Json::array({0, -1, 1025, 1.0, true, UINT64_MAX, "1", nullptr}))
				Check(viewportCall("viewport.capture", {{"maxEdge", invalid}})["error"]["code"] == "invalid_params");
			Check(viewportCall("viewport.capture", {{"path", "image.png"}})["error"]["code"] == "invalid_params");
			Check(captures == captureCount);
			Check(std::find(advertised.begin(), advertised.end(), Json("viewport.camera")) != advertised.end());
			Check(viewportCall("viewport.status")["result"]["mode"] == "editor");
			auto result = viewportCall("viewport.camera", {{"expectedRevision", beforeRevision}, {"mode", "scene"}});
			Check(result["ok"] == true && result["result"]["mode"] == "scene" &&
				  result["result"]["active"] == "editor");
			available = true;
			Check(viewportCall("viewport.status")["result"]["active"] == "scene");
			const auto calls = cameraCalls;
			Check(viewportCall("viewport.camera", {{"expectedRevision", Aster::UUID::Generate().ToString()},
												   {"mode", "editor"}})["error"]["code"] == "stale_revision");
			Check(viewportCall("viewport.camera", {{"expectedRevision", beforeRevision},
												   {"mode", "other"}})["error"]["code"] == "invalid_params");
			Check(viewportCall("viewport.camera", {{"expectedRevision", beforeRevision},
												   {"mode", 1}})["error"]["code"] == "invalid_params");
			Check(viewportCall("viewport.status", {{"extra", true}})["error"]["code"] == "invalid_params");
			Check(cameraCalls == calls && mode == "scene");
			Check(project.GetDocument().Save() == before && revision() == beforeRevision);
			project.GetDocument().BeginTransaction();
			Check(viewportCall("viewport.navigate",
							   {{"expectedRevision", revision()}, {"pan", {1, 2}}})["error"]["code"] == "busy");
			Check(navigations == navigationCount);
			Check(viewportCall("viewport.capture")["ok"] == true);
			Check(viewportCall("viewport.camera",
							   {{"expectedRevision", revision()}, {"mode", "editor"}})["error"]["code"] == "busy");
			Check(viewportCall("viewport.status")["result"]["mode"] == "scene");
			project.GetDocument().CancelTransaction();
			playing = true;
			Check(viewportCall("viewport.navigate", {{"expectedRevision", revision()}, {"zoom", 1}})["ok"] == true);
			Check(navigations == navigationCount + 1 && lastZoom == 1);
			Check(viewportCall("viewport.capture")["ok"] == true);
			Check(viewportCall("viewport.camera", {{"expectedRevision", revision()}, {"mode", "editor"}})["ok"] ==
				  true);
			Check(mode == "editor" && project.GetDocument().Save() == before);
		}
		std::cout << "Agent revisions, commands, conflicts, history, selection, camera and project control passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
