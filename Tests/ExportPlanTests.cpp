#include "Aster/Audio/AudioSourceComponent.h"
#include "Aster/Editor/ExportPlan.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/ScriptComponent.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>

namespace
{
	using Json = nlohmann::json;
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Export plan check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected export plan rejection");
	}
	void Write(const std::filesystem::path& path, std::string_view text)
	{
		std::ofstream output(path, std::ios::binary);
		output.write(text.data(), static_cast<std::streamsize>(text.size()));
		output.close();
		Check(static_cast<bool>(output));
	}
}
int main(int argc, char** argv)
{
	try
	{
		if (argc != 3)
			throw std::invalid_argument("Expected scratch and fixture roots");
		const auto root = std::filesystem::path(argv[1]) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root);
		for (const char* file : {"Triangle.glb", "Tone.wav"})
			std::filesystem::copy_file(std::filesystem::path(argv[2]) / file, root / file);
		Write(root / "Behavior.lua", "error('export planning must not execute Lua')");
		Aster::Scene scene;
		auto entity = scene.CreateEntity("Exported");
		scene.AddComponent<Aster::TransformComponent>(entity);
		scene.AddComponent<Aster::MeshRendererComponent>(entity, "Triangle.glb", 0);
		scene.AddComponent<Aster::ScriptComponent>(entity, "Behavior.lua");
		scene.AddComponent<Aster::AudioSourceComponent>(entity, "Tone.wav", 0.5f, false, false, false);
		const auto sceneBytes = Aster::SceneSerializer::Serialize(scene);
		Write(root / "Main.aster.json", sceneBytes);
		Aster::Scene prefab;
		prefab.CreateEntity("Prefab");
		Write(root / "Prefab.aster.json", Aster::SceneSerializer::Serialize(prefab));
		Write(root / "Game.asterproject", Json{{"format", "aster.project"},
											   {"version", 1},
											   {"name", "Export test"},
											   {"startScene", "Main.aster.json"}}
											  .dump());
		Aster::ProjectDocument project;
		project.Open(root / "Game.asterproject");
		const auto revision = project.GetDocument().GetRevision();
		Json recipe = {{"format", "aster.export"},
					   {"version", 1},
					   {"scenes", {"Prefab.aster.json"}},
					   {"assets", {"Triangle.glb", "Tone.wav", "Behavior.lua"}}};
		const auto plan = Aster::BuildExportPlan(project, recipe.dump());
		Check(plan.Name == "Export test" && plan.StartScene == "Main.aster.json" && plan.Files.size() == 5 &&
			  plan.Scenes.size() == 2 && plan.PayloadBytes > 1000);
		Check(project.GetDocument().Save() == sceneBytes && project.GetDocument().GetRevision() == revision &&
			  !project.IsModified() && !project.GetDocument().CanUndo());
		Write(root / "Game.asterexport", recipe.dump());
		const auto filePlan = Aster::BuildExportPlanFromFile(project, "Game.asterexport");
		Check(filePlan.Files == plan.Files && filePlan.Scenes == plan.Scenes &&
			  filePlan.PayloadBytes == plan.PayloadBytes);
		Check(Aster::BuildExportPlanFromFile(project, root / "Game.asterexport").Files == plan.Files);
		Reject([&] { Aster::BuildExportPlanFromFile(project, {}); });
		Reject([&] { Aster::BuildExportPlanFromFile(project, std::string("Game.asterexport") + '\0' + "ignored"); });
		Reject([&] { Aster::BuildExportPlanFromFile(project, "Missing.asterexport"); });
		Write(root / "Invalid.asterexport", "{}");
		Reject([&] { Aster::BuildExportPlanFromFile(project, "Invalid.asterexport"); });
		Write(root / "Oversized.asterexport", std::string(1024 * 1024 + 1, ' '));
		Reject([&] { Aster::BuildExportPlanFromFile(project, "Oversized.asterexport"); });
		Check(project.GetDocument().Save() == sceneBytes && project.GetDocument().GetRevision() == revision &&
			  !project.IsModified() && !project.GetDocument().CanUndo());
		for (const char* text :
			 {"{}", "[]",
			  "{\"format\":\"aster.export\",\"format\":\"aster.export\",\"version\":1,\"assets\":[],\"scenes\":[]}"})
			Reject([&] { Aster::BuildExportPlan(project, text); });
		for (const auto& invalid : {Json(3), Json("../Escape.bin"), Json("Missing.bin"), Json("behavior.lua")})
		{
			auto changed = recipe;
			changed["assets"].push_back(invalid);
			Reject([&] { Aster::BuildExportPlan(project, changed.dump()); });
		}
		for (const char* field : {"assets", "scenes"})
		{
			auto changed = recipe;
			changed[field] = Json::object();
			Reject([&] { Aster::BuildExportPlan(project, changed.dump()); });
		}
		auto missing = recipe;
		missing["assets"] = {"Triangle.glb", "Tone.wav"};
		Reject([&] { Aster::BuildExportPlan(project, missing.dump()); });
		auto many = recipe;
		many["scenes"] = Json::array();
		for (int index = 0; index < 64; ++index)
			many["scenes"].push_back("Prefab.aster.json");
		Reject([&] { Aster::BuildExportPlan(project, many.dump()); });
		Write(root / "Prefab.aster.json", "{}");
		Reject([&] { Aster::BuildExportPlan(project, recipe.dump()); });
		Write(root / "Prefab.aster.json", Aster::SceneSerializer::Serialize(prefab));
		scene.GetComponent<Aster::TagComponent>(entity).Tag = "Externally changed";
		Write(root / "Main.aster.json", Aster::SceneSerializer::Serialize(scene));
		Reject([&] { Aster::BuildExportPlan(project, recipe.dump()); });
		Write(root / "Main.aster.json", sceneBytes);
		project.GetDocument().BeginTransaction();
		Reject([&] { Aster::BuildExportPlan(project, recipe.dump()); });
		Reject([&] { Aster::BuildExportPlanFromFile(project, "Game.asterexport"); });
		project.GetDocument().CancelTransaction();
		Check(project.GetDocument().Apply(Json{
			{"format", "aster.commands"},
			{"version", 1},
			{"patch",
			 Json::array({{{"op", "replace"}, {"path", "/entities/0/components/Tag/name"}, {"value", "Unsaved"}}})}}
											  .dump()));
		Reject([&] { Aster::BuildExportPlan(project, recipe.dump()); });
		Check(project.GetDocument().Undo() && !project.IsModified());
		Aster::ProjectDocument unopened;
		Reject([&] { Aster::BuildExportPlan(unopened, recipe.dump()); });
		Reject([&] { Aster::BuildExportPlanFromFile(unopened, root / "Game.asterexport"); });
		Check(Aster::BuildExportPlan(project, recipe.dump()).Files == plan.Files);
		std::filesystem::create_directory(root / "Scenes");
		Write(root / "Scenes" / "Main.aster.json", sceneBytes);
		Write(root / "Nested.asterproject", Json{{"format", "aster.project"},
												 {"version", 1},
												 {"name", "Nested"},
												 {"startScene", "Scenes/Main.aster.json"}}
												.dump());
		project.Open(root / "Nested.asterproject");
		Check(Aster::BuildExportPlan(project, recipe.dump()).StartScene == "Scenes/Main.aster.json");
		std::cout << "Export manifest validation, asset decoding, bounds, portable paths, external changes and "
					 "read-only ownership passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
