#include "Aster/Assets/SceneAssets.h"
#include "Aster/Editor/ExportPlan.h"
#include "Aster/Editor/PlaySession.h"
#include <fstream>
#include <iostream>
#include <set>
#include <source_location>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Integrated validation failed at line " + std::to_string(location.line()));
	}
}

int main(int argc, char** argv)
{
	try
	{
		Check(argc == 2);
		const auto root = std::filesystem::canonical(argv[1]);
		Aster::ProjectDocument project;
		project.Open(root / "EngineValidation.asterproject");
		const auto baseline = project.GetDocument().Save();
		const auto revision = project.GetDocument().GetRevision();
		std::set<std::type_index> types;
		for (auto entity : project.GetDocument().GetScene().GetEntities())
			for (auto type : project.GetDocument().GetScene().GetComponentTypes(entity))
				types.insert(type);
		Check(types.size() == 11); // Every currently serializable scene component.
		std::ifstream input(root / "EngineValidation.asterexport", std::ios::binary);
		Check(static_cast<bool>(input));
		const std::string recipe((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
		const auto plan = Aster::BuildExportPlan(project, recipe);
		Check(plan.Scenes.size() == 2 && plan.Files.size() == 8);
		Aster::SceneAssets assets(root);
		Check(assets.Prepare(project.GetDocument().GetScene()).size() == 2);
		Check(assets.PrepareEnvironment(project.GetDocument().GetScene()).has_value());
		Aster::InputState controls;
		Aster::PlaySession play;
		play.Start(project.GetDocument(), root, &controls);
		play.SetPaused(true);
		for (int tick = 0; tick < 8; ++tick)
		{
			controls.SetKey(Aster::Key::Space, tick % 2 == 0);
			controls.SetMouseButton(Aster::MouseButton::Left, tick % 2 == 0);
			controls.SetCursorPosition({tick, tick + 1});
			controls.AddScroll({0, 1});
			play.Step();
			Check(play.GetTickCount() == static_cast<uint64_t>(tick + 1));
			Check(assets.Prepare(*play.GetScene()).size() == 2);
			Check(assets.PrepareEnvironment(*play.GetScene()).has_value());
		}
		const auto* scene = play.GetScene();
		const auto controller = scene->FindEntity(Aster::UUID::Parse("0b4d5bb5-54e8-4e7d-9e00-000000000600"));
		Check(scene->GetEntityCount() == 4 &&
			  scene->GetComponent<Aster::TagComponent>(controller).Tag == "Validation tick 8");
		Check(Aster::SceneSerializer::Serialize(*scene) != baseline);
		play.Stop();
		Check(!play.GetScene() && play.GetState() == Aster::PlayState::Stopped);
		Check(project.GetDocument().Save() == baseline && project.GetDocument().GetRevision() == revision &&
			  !project.IsModified());
		std::cout << "All 11 components and gameplay API validation completed eight isolated ticks with real assets, "
					 "prefab, physics, input and offline audio\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
