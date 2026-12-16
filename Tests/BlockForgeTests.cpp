#include "Aster/Assets/SceneAssets.h"
#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/ExportPlan.h"
#include "Aster/Editor/PlaySession.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/SceneCamera.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/GameStorage.h"
#include "Aster/Scripting/ScriptWorld.h"
#include <array>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("BlockForge check failed at line " + std::to_string(location.line()));
	}
	std::string Read(const std::filesystem::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		Check(static_cast<bool>(file));
		std::string text{(std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>()};
		std::erase(text, '\r');
		return text;
	}
	std::string RunLua(std::string_view source)
	{
		Aster::Scene testScene;
		auto owner = testScene.CreateEntity("Work order test");
		testScene.AddComponent<Aster::ScriptComponent>(owner, Aster::ScriptComponent{"Scripts/BlockForge.lua"});
		Aster::ScriptWorld world(testScene, [&](std::string_view) { return std::string(source); });
		world.Step();
		const auto name = testScene.GetComponent<Aster::TagComponent>(owner).Tag;
		world.Stop();
		return name;
	}
	void StorageChecks()
	{
		const auto root =
			std::filesystem::canonical(std::filesystem::temp_directory_path()) / Aster::UUID::Generate().ToString();
		struct Cleanup
		{
			std::filesystem::path Root;
			~Cleanup()
			{
				std::error_code ignored;
				std::filesystem::remove_all(Root, ignored);
			}
		} cleanup{root};
		Aster::GameStorage first(root, "test-one"), second(root, "test-two");
		Check(!first.Read("profile"));
		first.Write("profile", std::string_view("a\0b", 3));
		Check(first.Read("profile") == std::string("a\0b", 3));
		Check(!second.Read("profile"));
		first.Write("profile", "replacement");
		auto rejects = [](auto action)
		{
			try
			{
				action();
			}
			catch (const std::exception&)
			{
				return true;
			}
			return false;
		};
		Check(rejects([&] { first.Write("../profile", "bad"); }));
		Check(rejects([&] { first.Read("c:/profile"); }));
		Check(rejects([&] { first.Write("profile", std::string(Aster::GameStorage::MaxBytes + 1, 'x')); }));
		Check(first.Read("profile") == "replacement");
		Aster::Scene scene;
		auto entity = scene.CreateEntity("Storage test");
		scene.AddComponent<Aster::ScriptComponent>(entity, Aster::ScriptComponent{"Scripts/BlockForge.lua"});
		Aster::ScriptWorld scripts(
			scene,
			[](std::string_view)
			{
				return R"(return {OnCreate=function(self)
				assert(Aster.ReadSave('profile')=='replacement')
				assert(Aster.WriteSave('profile','lua'))
				local value,reason=Aster.ReadSave('../profile')
				assert(value==nil and reason=='storage error')
			end})";
			},
			nullptr, {}, nullptr, nullptr, &first);
		scripts.Step();
		scripts.Stop();
		Check(first.Read("profile") == "lua");
		RunLua(R"(return {OnCreate=function()
			local value,reason=Aster.ReadSave('profile')
			assert(value==nil and reason=='disabled')
			assert(not Aster.WriteSave('profile','editor'))
		end})");
	}

	std::string Status(const Aster::PlaySession& play)
	{
		const auto& scene = *play.GetScene();
		return scene
			.GetComponent<Aster::TagComponent>(
				scene.FindEntity(Aster::UUID::Parse("bf010000-0000-4000-8000-000000000001")))
			.Tag;
	}
	void Press(Aster::PlaySession& play, Aster::InputState& input, Aster::Key key)
	{
		input.SetKey(key, true);
		input.SetKey(key, false);
		play.Step();
	}
	int Value(const Aster::PlaySession& play, std::string_view name)
	{
		const auto status = Status(play);
		return std::stoi(status.substr(status.find(std::string(name) + "=") + name.size() + 1));
	}
	void Click(Aster::PlaySession& play, Aster::InputState& input, double x, double y,
			   Aster::MouseButton button = Aster::MouseButton::Left)
	{
		const auto camera = Aster::GetSceneCamera(*play.GetScene());
		const auto matrix = camera->Camera.GetProjection(1280.0f / 720.0f) * camera->Transform.GetViewMatrix();
		input.SetViewport({{80, 100}, {1280, 720}, matrix});
		const auto clip = matrix * glm::vec4(static_cast<float>(x), static_cast<float>(y), 0, 1);
		const auto uv = glm::vec2(clip) / clip.w * 0.5f + 0.5f;
		input.SetCursorPosition(glm::dvec2(80, 100) + glm::dvec2(uv) * glm::dvec2(1280, 720));
		input.SetMouseButton(button, true);
		input.SetMouseButton(button, false);
		play.Step();
	}
	void MouseSquare(Aster::PlaySession& play, Aster::InputState& input)
	{
		for (auto point : {glm::dvec2(-4.8, 1.7), glm::dvec2(-3.4, 1.7), glm::dvec2(-4.8, 3.1), glm::dvec2(-3.4, 3.1)})
			Click(play, input, point.x, point.y);
	}
	struct Recipe
	{
		std::vector<glm::ivec2> Cells;
		int X;
	};
	void CareerBatch(Aster::PlaySession& play, Aster::InputState& input, const std::vector<Recipe>& batch)
	{
		std::map<int, int> destinations;
		for (const auto& item : batch)
		{
			Press(play, input, Aster::Key::C);
			for (auto cell : item.Cells)
				Click(play, input, -5.5 + (static_cast<double>(cell.x) + 0.5) * 1.4,
					  1 + (static_cast<double>(cell.y) + 0.5) * 1.4);
			Press(play, input, Aster::Key::Enter);
			destinations.emplace(Value(play, "serial"), item.X);
		}
		Press(play, input, Aster::Key::F);
		while (Status(play).find("phase=processing") != std::string::npos)
		{
			const int x = destinations.at(Value(play, "piece"));
			while (Value(play, "x") != x)
				Press(play, input, Value(play, "x") < x ? Aster::Key::Right : Aster::Key::Left);
			Press(play, input, Aster::Key::Space);
		}
	}
	size_t Visible(const Aster::PlaySession& play, std::string_view name)
	{
		size_t count = 0;
		for (auto handle : play.GetScene()->GetEntities())
			if (play.GetScene()->GetComponent<Aster::TagComponent>(handle).Tag == name &&
				play.GetScene()->HasComponent<Aster::MeshRendererComponent>(handle))
				++count;
		return count;
	}
	void Square(Aster::PlaySession& play, Aster::InputState& input)
	{
		for (auto key : {Aster::Key::C, Aster::Key::Space, Aster::Key::Right, Aster::Key::Space, Aster::Key::Up,
						 Aster::Key::Space, Aster::Key::Left, Aster::Key::Space, Aster::Key::Enter, Aster::Key::Down})
			Press(play, input, key);
	}
}
int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		Check(arguments.size() == 2);
		StorageChecks();
		const auto root = std::filesystem::canonical(Aster::PathFromUTF8(arguments[1]));
		std::string bundle = "-- Generated by tools/GenerateBlockForge.py; edit BlockForge/*.lua instead.\n";
		for (const auto* module : {"Config", "Geometry", "Economy", "Objectives", "WorkOrders", "Puzzles", "Simulation",
								   "Reference", "Career", "Saves", "Font", "Layout", "Presentation", "Screens", "Main"})
		{
			if (module != std::string_view("Config"))
				bundle += "\n";
			bundle += Read(root / "Scripts/BlockForge" / (std::string(module) + ".lua"));
		}
		Check(bundle == Read(root / "Scripts/BlockForge.lua"));
		for (const auto* invalid : {"Width=0", "Grid=0", "Recovery=1.1", "MinSize=5,MaxSize=4", "MinBatch=0",
									"FallSeconds=0", "Seed=1.5", "Unknown=1"})
		{
			Aster::Scene invalidScene;
			auto owner = invalidScene.CreateEntity("Invalid configuration");
			invalidScene.AddComponent<Aster::ScriptComponent>(owner, Aster::ScriptComponent{"Scripts/BlockForge.lua"});
			const auto invalidSource =
				Read(root / "Scripts/BlockForge/Config.lua") + "\nconfiguration({" + invalid + "})\nreturn {}";
			Aster::ScriptWorld invalidScripts(invalidScene, [&](std::string_view) { return invalidSource; });
			bool rejected = false;
			try
			{
				invalidScripts.Step();
			}
			catch (const std::runtime_error&)
			{
				rejected = true;
			}
			Check(rejected);
			invalidScripts.Stop();
		}
		for (const auto* invalidTag :
			 {"BlockForge initial -1 0", "BlockForge initial 10 0", "BlockForge config Width=0",
			  "BlockForge config RandomDelivery=1", "BlockForge config typo"})
		{
			Aster::Scene invalidScene;
			auto owner = invalidScene.CreateEntity("Invalid developer scene");
			invalidScene.CreateEntity(invalidTag);
			invalidScene.AddComponent<Aster::ScriptComponent>(owner, Aster::ScriptComponent{"Scripts/BlockForge.lua"});
			Aster::InputState invalidInput;
			Aster::ScriptWorld invalidScripts(
				invalidScene, [&](std::string_view) { return bundle; }, nullptr, {}, nullptr, &invalidInput);
			bool rejected = false;
			try
			{
				invalidScripts.Step();
			}
			catch (const std::runtime_error&)
			{
				rejected = true;
			}
			Check(rejected);
			invalidScripts.Stop();
		}
		std::string source;
		for (const auto* module : {"Config", "Geometry", "Economy", "Objectives", "WorkOrders", "Puzzles", "Simulation",
								   "Reference", "Career", "Saves", "Font", "Layout"})
			source += Read(root / "Scripts/BlockForge" / (std::string(module) + ".lua")) + "\n";
		const auto shared = source;
		source += Read(root.parent_path() / "Tests/BlockForgeSimulation.lua");
		Aster::Scene scene;
		const auto entity = scene.CreateEntity("Simulation tests");
		scene.AddComponent<Aster::ScriptComponent>(entity, Aster::ScriptComponent{"Scripts/BlockForge.lua"});
		Aster::ScriptWorld scripts(scene, [&](std::string_view) { return source; });
		scripts.Step();
		Check(scene.GetComponent<Aster::TagComponent>(entity).Tag == "BlockForge simulation passed");
		scripts.Stop();
		RunLua(shared + Read(root.parent_path() / "Tests/BlockForgeCareer.lua"));
		const std::array<std::string, 6> permutations{"{1,2,3}", "{1,3,2}", "{2,1,3}", "{2,3,1}", "{3,1,2}", "{3,2,1}"};
		for (int training = 1; training <= 3; ++training)
		{
			std::set<std::string> traces;
			for (const auto& firstPermutation : permutations)
				for (size_t second = 0; second < (training == 3 ? 6u : 1u); ++second)
				{
					const auto replay = "local g=Reference.Solve(WorkOrders.Training[" + std::to_string(training) +
										"],1907,{" + firstPermutation + "," + permutations[second] +
										"}) return {OnCreate=function(self) self:SetName(g.Replay) end}";
					traces.insert(RunLua(shared + replay));
				}
			Check(traces.size() == (training == 3 ? 36u : 6u));
		}
		for (int job = 1; job <= 4; ++job)
			for (int seed = 0; seed <= 32; ++seed)
				RunLua(shared + "Reference.Solve(WorkOrders.Jobs[" + std::to_string(job) + "]," +
					   std::to_string(seed == 0 ? 1907 : seed) + ") return {}");
		for (int puzzle = 1; puzzle <= 5; ++puzzle)
		{
			const bool permute = puzzle == 2 || puzzle == 3;
			std::set<std::string> traces;
			const int lines[] = {0, 2, 1, 0, 2};
			for (size_t i = 0; i < (permute ? permutations.size() : 1); ++i)
			{
				const auto puzzleReplay =
					"local p=Puzzles.Orders[" + std::to_string(puzzle) + "] local g=Reference.Solve(p,nil,{" +
					permutations[i] + "}) assert(g.lines==" + std::to_string(lines[puzzle - 1]) +
					" and g.recovered==g.lines*6) return {OnCreate=function(self) self:SetName(g.Replay) end}";
				traces.insert(RunLua(shared + puzzleReplay));
			}
			Check(traces.size() == (permute ? 6u : 1u));
		}

		for (const auto* invalid :
			 {"o.Width=0", "o.Height=0", "o.Recovery=1.1", "o.Seed=0.5", "o.Allocation=-1", "o.RequiredReserve=0.5",
			  "o.Start[2]=o.Start[1]", "o.Start[1][1]=10", "o.Start[1].material='reinforced'", "o.Target={{0,0}}",
			  "o.RandomDelivery='yes'", "o.Reference.Expenditure=13", "o.Target={{0,0},{0,0}}",
			  "o.Constraints.MinBatch=4", "o.Target={}; for x=0,9 do o.Target[#o.Target+1]={x,0} end"})
		{
			bool rejected = false;
			try
			{
				RunLua(shared + "local o=WorkOrders.Jobs[1] " + invalid + " WorkOrders.Validate(o) return {}");
			}
			catch (const std::runtime_error&)
			{
				rejected = true;
			}
			Check(rejected);
		}
		bool invalidAllowance = false;
		try
		{
			RunLua(shared + "Game.New(configuration({BaseAllowance=11})) return {}");
		}
		catch (const std::runtime_error&)
		{
			invalidAllowance = true;
		}
		Check(invalidAllowance);
		bool invalidStartup = false;
		try
		{
			RunLua(shared + "Game.New(configuration({StartingMaterial=0})) return {}");
		}
		catch (const std::runtime_error&)
		{
			invalidStartup = true;
		}
		Check(invalidStartup);
		std::cout << "Training permutations and ordinary seeds 1..32 plus 1907 proved with real simulation\n";
		Aster::ProjectDocument project;
		project.Open(root / "BlockForge.asterproject");
		const auto baseline = project.GetDocument().Save();
		const auto revision = project.GetDocument().GetRevision();
		Check(Aster::BuildExportPlan(project, Read(root / "BlockForge.asterexport")).Files.size() == 3);
		Aster::InputState input;
		Aster::PlaySession play;
		play.Start(project.GetDocument(), root, &input);
		play.SetPaused(true);
		play.Step();
		Press(play, input, Aster::Key::D2); // Explicit menu route into the shared Endless mode.
		Check(Status(play).find("phase=fabrication material=24") != std::string::npos);
		Press(play, input, Aster::Key::F);
		Check(Status(play).find("phase=fabrication") != std::string::npos);
		Press(play, input, Aster::Key::Enter);
		Check(Status(play).find("material=24 batch=0") != std::string::npos);
		Square(play, input);
		Check(Status(play).find("material=20 batch=1") != std::string::npos);
		Press(play, input, Aster::Key::Backspace);
		Check(Status(play).find("material=24 batch=0") != std::string::npos);
		Press(play, input, Aster::Key::R);
		for (int i = 0; i < 3; ++i)
			Square(play, input);
		Check(Status(play).find("material=12 batch=3") != std::string::npos);
		Aster::SceneAssets assets(root);
		Check(!assets.Prepare(*play.GetScene()).empty());
		Check(assets.GetModel("Assets/BlockForge.gltf")->Meshes.size() == 116);
		Press(play, input, Aster::Key::P);
		const auto paused = Status(play);
		Press(play, input, Aster::Key::F);
		Check(Status(play) == paused);
		Press(play, input, Aster::Key::P);
		Press(play, input, Aster::Key::F);
		Check(Status(play).find("phase=processing") != std::string::npos);
		size_t activeCells = 0;
		for (auto cell : play.GetScene()->GetEntities())
		{
			const auto& tag = play.GetScene()->GetComponent<Aster::TagComponent>(cell).Tag;
			if (tag == "BlockForge active")
			{
				++activeCells;
				Check(play.GetScene()->GetComponent<Aster::TransformComponent>(cell).Position.z > 0.0f);
			}
		}
		Check(activeCells == 4);
		const auto first = Status(play);
		Press(play, input, Aster::Key::P);
		const auto frozen = Status(play);
		for (int i = 0; i < 90; ++i)
			play.Step();
		Check(Status(play) == frozen);
		Press(play, input, Aster::Key::P);
		input.SetFocused(false);
		const auto unfocused = Status(play);
		for (int i = 0; i < 90; ++i)
			play.Step();
		Check(Status(play) == unfocused);
		input.SetFocused(true);
		for (int i = 0; i < 3; ++i)
			Press(play, input, Aster::Key::Space);
		Check(Status(play).find("phase=fabrication material=24 batch=0 processed=3") != std::string::npos);
		Press(play, input, Aster::Key::R);
		for (int i = 0; i < 3; ++i)
			Square(play, input);
		Press(play, input, Aster::Key::F);
		// IDs, queue, seed, position and all statistics reproduce after restart.
		Check(Status(play) == first);
		// Drive the actual shipped interface entirely with mouse clicks.
		Press(play, input, Aster::Key::R);
		Click(play, input, -2, -2.8); // Disabled Add cannot manufacture an empty draft.
		Check(Value(play, "batch") == 0 && Value(play, "material") == 24);
		MouseSquare(play, input);
		Click(play, input, -4.8, 1.7); // Idempotent placement.
		Check(Value(play, "draft") == 4);
		Click(play, input, -4.8, 1.7, Aster::MouseButton::Right);
		Click(play, input, -4.8, 1.7, Aster::MouseButton::Right);
		Check(Value(play, "draft") == 3);
		Click(play, input, -4.8, 1.7);
		Click(play, input, -3.8, -1.1); // Third palette color.
		Check(Value(play, "color") == 3);
		Click(play, input, -2, -2.8);
		Check(Value(play, "batch") == 1 && Value(play, "material") == 20);
		MouseSquare(play, input);
		Click(play, input, -2, -2.8);
		Check(Value(play, "batch") == 2);
		Click(play, input, 3.4, 2); // Select first collection tile directly.
		Check(Value(play, "selected") == 1);
		Click(play, input, 5, 7.5); // Edit selected.
		Check(Value(play, "editing") == 1 && Value(play, "draft") == 4 && Value(play, "color") == 3);
		Click(play, input, -4.8, 1.7, Aster::MouseButton::Right);
		Click(play, input, -2, -2.8); // Invalid Save retains original and its resources.
		Check(Value(play, "editing") == 1 && Value(play, "material") == 16);
		Click(play, input, -2, -6); // Cancel.
		Check(Value(play, "editing") == 0 && Value(play, "material") == 16);
		Click(play, input, 5, 7.5);
		Click(play, input, -1, -1.1); // Recolor and save, preserving cost and identity.
		Check(Value(play, "color") == 7);
		Click(play, input, -2, -2.8);
		Check(Value(play, "editing") == 0 && Value(play, "material") == 16);
		// Outside the supplied viewport cannot paint or activate a button.
		const auto invalidClick = Status(play);
		input.SetCursorPosition({10, 10});
		input.SetMouseButton(Aster::MouseButton::Left, true);
		input.SetMouseButton(Aster::MouseButton::Left, false);
		play.Step();
		Check(Status(play) == invalidClick);
		Click(play, input, 12, 7.5); // Remove selected once, then clear draft/add third batch.
		Check(Value(play, "batch") == 1 && Value(play, "material") == 20);
		MouseSquare(play, input);
		Click(play, input, -2, -2.8);
		MouseSquare(play, input);
		Click(play, input, -2, -2.8);
		Click(play, input, -2, -7.7);
		Check(Status(play).find("phase=processing") != std::string::npos);
		const auto processing = Value(play, "processed");
		Click(play, input, -2, -2.8); // A fabrication button position is inert during Processing.
		Check(Value(play, "processed") == processing);
		Press(play, input, Aster::Key::R);
		Click(play, input, 0.8, 7.3); // Hover/click last grid cell, independent of keyboard cursor.
		Press(play, input, Aster::Key::Up);
		bool keyboardCursor = false;
		for (auto cursorEntity : play.GetScene()->GetEntities())
			if (play.GetScene()->GetComponent<Aster::TagComponent>(cursorEntity).Tag == "BlockForge cursor" &&
				play.GetScene()->HasComponent<Aster::MeshRendererComponent>(cursorEntity))
			{
				const auto p = play.GetScene()->GetComponent<Aster::TransformComponent>(cursorEntity).Position;
				keyboardCursor = std::abs(p.x + 4.8f) < 0.001f && std::abs(p.y - 3.1f) < 0.001f;
			}
		Check(keyboardCursor);
		Press(play, input, Aster::Key::Space);
		Check(Value(play, "draft") == 2);
		// Full real-input vertical loop: menu -> training -> terminal -> recovery -> fabrication -> report.
		Press(play, input, Aster::Key::M);
		Check(Status(play).find("screen=confirm") != std::string::npos);
		Press(play, input, Aster::Key::Enter);
		Check(Status(play).find("screen=menu") != std::string::npos);
		Press(play, input, Aster::Key::D1);
		Check(Status(play).find("screen=slots") != std::string::npos);
		Press(play, input, Aster::Key::D1);
		Check(Status(play).find("screen=briefing") != std::string::npos);
		Press(play, input, Aster::Key::Enter);
		Check(Value(play, "material") == 12 && Visible(play, "BlockForge blueprint overlay") == 12);
		Press(play, input, Aster::Key::B);
		Check(Visible(play, "BlockForge blueprint overlay") == 0);
		Press(play, input, Aster::Key::B);
		Check(Visible(play, "BlockForge blueprint overlay") == 12);
		Press(play, input, Aster::Key::R);
		Check(Status(play).find("screen=confirm") != std::string::npos);
		Press(play, input, Aster::Key::Q);
		Check(Value(play, "material") == 12);
		const std::vector<glm::ivec2> squareCells{{0, 0}, {1, 0}, {0, 1}, {1, 1}};
		const std::vector<Recipe> product{
			{squareCells, 0}, {{{0, 0}, {1, 0}, {0, 1}, {0, 2}}, 3}, {{{0, 0}, {1, 0}, {2, 0}, {3, 0}}, 6}};
		const std::vector<Recipe> reclaim{{squareCells, 0}, {squareCells, 4}, {squareCells, 8}};
		CareerBatch(play, input, product);
		Check(Status(play).find("screen=report") != std::string::npos && Value(play, "credits") == 0);
		Press(play, input, Aster::Key::Enter);
		Press(play, input, Aster::Key::Enter);
		CareerBatch(play, input, reclaim);
		Check(Status(play).find("screen=report") != std::string::npos);
		Press(play, input, Aster::Key::Enter);
		Press(play, input, Aster::Key::Enter);
		CareerBatch(play, input, reclaim);
		Check(Status(play).find("phase=fabrication") != std::string::npos);
		CareerBatch(play, input, product);
		Check(Value(play, "credits") == 50 && Value(play, "reserve") == 24);
		Press(play, input, Aster::Key::Enter);
		Check(Status(play).find("screen=terminal") != std::string::npos);
		Press(play, input, Aster::Key::D1);
		Check(Status(play).find("screen=terminal") != std::string::npos);
		Press(play, input, Aster::Key::Enter);
		Check(Status(play).find("screen=briefing") != std::string::npos);
		Press(play, input, Aster::Key::Enter);
		Check(Value(play, "material") == 36);
		CareerBatch(play, input, reclaim);
		Check(Value(play, "reserve") == 36 && Value(play, "credits") == 75 && Value(play, "completed") == 1);
		Press(play, input, Aster::Key::Enter);
		Press(play, input, Aster::Key::D2);
		Check(Status(play).find("screen=terminal") != std::string::npos);
		Press(play, input, Aster::Key::Enter);
		Check(Status(play).find("screen=briefing") != std::string::npos);
		Press(play, input, Aster::Key::Enter); // Page now offers the two-batch fabrication job.
		CareerBatch(play, input, reclaim);
		CareerBatch(play, input, reclaim);
		Check(Value(play, "reserve") == 24 && Value(play, "credits") == 195 && Value(play, "completed") == 2);
		Press(play, input, Aster::Key::Enter);
		Press(play, input, Aster::Key::D1);
		Check(Status(play).find("screen=terminal") != std::string::npos);
		Press(play, input, Aster::Key::Enter);
		Check(Status(play).find("screen=briefing") != std::string::npos);
		Press(play, input, Aster::Key::Enter);
		Press(play, input, Aster::Key::M);
		Press(play, input, Aster::Key::Q);
		Check(Value(play, "material") == 36);
		Press(play, input, Aster::Key::M);
		Press(play, input, Aster::Key::Enter);
		Check(Value(play, "reserve") == 24 && Value(play, "credits") == 195 && Value(play, "failed") == 1);
		Press(play, input, Aster::Key::Enter);
		Check(Status(play).find("screen=menu") != std::string::npos);
		Press(play, input, Aster::Key::D2);
		Check(Value(play, "material") == 24); // Endless has a separate material account.
		Press(play, input, Aster::Key::M);
		Press(play, input, Aster::Key::Enter);
		Press(play, input, Aster::Key::D1);
		Press(play, input, Aster::Key::D1);
		Check(Status(play).find("screen=terminal") != std::string::npos && Value(play, "credits") == 195);
		Press(play, input, Aster::Key::R);
		Press(play, input, Aster::Key::Q);
		Check(Value(play, "credits") == 195);
		Press(play, input, Aster::Key::R);
		Press(play, input, Aster::Key::Enter);
		Check(Status(play).find("screen=slots") != std::string::npos);
		Press(play, input, Aster::Key::D1);
		Check(Status(play).find("screen=briefing") != std::string::npos && Value(play, "credits") == 0);
		Press(play, input, Aster::Key::M);
		Press(play, input, Aster::Key::Enter);
		Press(play, input, Aster::Key::Enter);
		Press(play, input, Aster::Key::D3);
		Check(Status(play).find("screen=puzzles") != std::string::npos);
		Press(play, input, Aster::Key::D1);
		Check(Value(play, "material") == 12);
		CareerBatch(play, input,
					{{{{0, 0}, {1, 0}, {1, 1}, {2, 1}}, 1},
					 {{{0, 0}, {0, 1}, {1, 1}, {2, 1}}, 2},
					 {{{0, 0}, {1, 0}, {2, 0}, {1, 1}}, 3}});
		Check(Status(play).find("screen=puzzle-result") != std::string::npos);
		Press(play, input, Aster::Key::R);
		Check(Value(play, "material") == 12 && Value(play, "processed") == 0);
		Press(play, input, Aster::Key::M);
		Check(Status(play).find("screen=puzzles") != std::string::npos);

		play.Stop();
		Check(project.GetDocument().Save() == baseline && project.GetDocument().GetRevision() == revision);
		std::cout
			<< "BlockForge simulation, interactive fabrication, assets/export and authoring preservation passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
