#include "Aster/Assets/SceneAssets.h"
#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/ExportPlan.h"
#include "Aster/Editor/PlaySession.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/TransformComponent.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <set>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("BlockFall check failed at line " + std::to_string(location.line()));
	}
	std::string Status(const Aster::PlaySession& play)
	{
		const auto& scene = *play.GetScene();
		return scene
			.GetComponent<Aster::TagComponent>(
				scene.FindEntity(Aster::UUID::Parse("0b4d5bb5-54e8-4e7d-9e00-000000001000")))
			.Tag;
	}
	int Value(const Aster::PlaySession& play, std::string_view name)
	{
		const auto status = Status(play);
		return std::stoi(status.substr(status.find(std::string(name) + "=") + name.size() + 1));
	}
	size_t Count(const Aster::PlaySession& play, std::string_view prefix)
	{
		size_t result = 0;
		const auto& scene = *play.GetScene();
		for (auto entity : scene.GetEntities())
			result += scene.GetComponent<Aster::TagComponent>(entity).Tag.starts_with(prefix);
		return result;
	}
	void Press(Aster::PlaySession& play, Aster::InputState& input, Aster::Key key)
	{
		input.SetKey(key, true);
		play.Step();
		input.SetKey(key, false);
		play.Step();
	}
	int Counter(const Aster::PlaySession& play, int base, int digits)
	{
		int value = 0;
		const auto& scene = *play.GetScene();
		for (int index = 0; index < digits; ++index)
		{
			char suffix[13];
			std::snprintf(suffix, sizeof(suffix), "%012x", static_cast<unsigned int>(base + index));
			const auto entity = scene.FindEntity(Aster::UUID::Parse(std::string("0b4d5bb5-54e8-4e7d-9e00-") + suffix));
			const auto mesh = scene.GetComponent<Aster::MeshRendererComponent>(entity).MeshIndex;
			Check(mesh >= 10 && mesh < 20);
			value = value * 10 + static_cast<int>(mesh - 10);
		}
		return value;
	}
	void ClearRows(const std::filesystem::path& root, std::string_view baseline, int count)
	{
		auto scene = nlohmann::json::parse(baseline);
		scene["entities"][0]["components"]["Tag"]["name"] = count == 2 ? "BlockFall seed=8" : "BlockFall seed=4";
		for (int row = 0; row < count; ++row)
			for (int x = 0; x < 10; ++x)
			{
				const auto y = count == 3 ? row + 1 : row;
				if (count == 1 ? (x >= 3 && x <= 6) : count == 2 ? (x == 4 || x == 5) : x == 4)
					continue;
				scene["entities"].push_back(
					{{"id", Aster::UUID::Generate().ToString()},
					 {"components",
					  {{"Tag", {{"name", "BlockFall cell " + std::to_string(x) + " " + std::to_string(y)}}},
					   {"Transform",
						{{"position", {x - 4.5, y - 9.5, 0}}, {"rotation", {1, 0, 0, 0}}, {"scale", {1, 1, 1}}}},
					   {"MeshRenderer", {{"asset", "Assets/BlockFall.gltf"}, {"mesh", 0}}}}}});
			}
		Aster::SceneDocument document;
		document.Load(scene.dump());
		const auto authored = document.Save();
		Aster::InputState input;
		Aster::PlaySession play;
		play.Start(document, root, &input);
		play.SetPaused(true);
		play.Step();
		Check(Status(play).find(count == 2 ? "piece=O" : "piece=I") != std::string::npos);
		if (count >= 3)
			Press(play, input, Aster::Key::Up);
		Press(play, input, Aster::Key::Space);
		Check(Value(play, "lines") == count && Counter(play, 0x1110, 3) == count);
		const int expectedScore = (count == 1	? 100
								   : count == 2 ? 300
								   : count == 3 ? 500
												: 800) +
								  (count < 3 ? 36 : 32);
		Check(Value(play, "score") == expectedScore && Counter(play, 0x1100, 6) == expectedScore);
		Check(Count(play, "BlockFall cell ") == (count == 3 ? 1 : 0));
		Press(play, input, Aster::Key::R);
		Check(Value(play, "lines") == 0 && Value(play, "score") == 0);
		Check(Count(play, "BlockFall cell ") == (count == 1 ? 6 : count == 2 ? 16 : count == 3 ? 27 : 36));
		play.Stop();
		Check(document.Save() == authored);
	}
	void InvalidLevel(const std::filesystem::path& root, std::string_view baseline, std::string_view mode)
	{
		auto scene = nlohmann::json::parse(baseline);
		if (mode == "seed")
			scene["entities"][0]["components"]["Tag"]["name"] = "BlockFall seed=1.5";
		const int count = mode == "full" ? 10 : mode == "duplicate" ? 2 : 1;
		for (int index = 0; index < count; ++index)
		{
			const auto x = mode == "negative" ? -1 : mode == "duplicate" ? 0 : index;
			scene["entities"].push_back(
				{{"id", Aster::UUID::Generate().ToString()},
				 {"components",
				  {{"Tag", {{"name", "BlockFall cell " + std::to_string(x) + " 0"}}},
				   {"Transform", {{"position", {0, 0, 0}}, {"rotation", {1, 0, 0, 0}}, {"scale", {1, 1, 1}}}},
				   {"MeshRenderer", {{"asset", "Assets/BlockFall.gltf"}, {"mesh", mode == "mesh" ? 7 : 0}}}}}});
		}
		Aster::SceneDocument document;
		document.Load(scene.dump());
		const auto authored = document.Save();
		Aster::InputState input;
		Aster::PlaySession play;
		play.Start(document, root, &input);
		play.SetPaused(true);
		bool rejected = false;
		try
		{
			play.Step();
		}
		catch (const std::runtime_error& error)
		{
			rejected = std::string(error.what()).find("BlockFall.lua") != std::string::npos;
		}
		Check(rejected && play.GetState() == Aster::PlayState::Faulted);
		play.Stop();
		Check(document.Save() == authored);
	}
}
int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		Check(arguments.size() == 2);
		const auto root = std::filesystem::canonical(Aster::PathFromUTF8(arguments[1]));
		Aster::ProjectDocument project;
		project.Open(root / "BlockFall.asterproject");
		const auto baseline = project.GetDocument().Save();
		const auto revision = project.GetDocument().GetRevision();
		std::ifstream inputFile(root / "BlockFall.asterexport", std::ios::binary);
		Check(static_cast<bool>(inputFile));
		const std::string recipe((std::istreambuf_iterator<char>(inputFile)), std::istreambuf_iterator<char>());
		Check(Aster::BuildExportPlan(project, recipe).Files.size() == 5);
		Aster::InputState input;
		Aster::PlaySession play;
		play.Start(project.GetDocument(), root, &input);
		play.SetPaused(true);
		play.Step();
		std::cout << Status(play) << '\n';
		Check(Count(play, "BlockFall active ") == 4 && Count(play, "BlockFall ghost ") == 4 &&
			  Count(play, "BlockFall next ") == 4);
		Check(Value(play, "score") == 0 && Value(play, "lines") == 0 && Value(play, "x") == 4);
		Aster::SceneAssets assets(root);
		Check(assets.Prepare(*play.GetScene()).size() == 32);
		Check(assets.GetModel("Assets/BlockFall.gltf")->Meshes.size() == 32);
		// Both native edges may arrive before one fixed update. A short tap must
		// still move once even though the held state is already false.
		input.SetKey(Aster::Key::D, true);
		input.SetKey(Aster::Key::D, false);
		play.Step();
		Check(Value(play, "x") == 5);
		input.SetKey(Aster::Key::A, true);
		input.SetKey(Aster::Key::A, false);
		play.Step();
		Check(Value(play, "x") == 4);
		input.SetKey(Aster::Key::Down, true);
		input.SetKey(Aster::Key::Down, false);
		play.Step();
		Check(Value(play, "y") == 17 && Value(play, "score") == 1);
		Press(play, input, Aster::Key::R);
		Press(play, input, Aster::Key::Right);
		Check(Value(play, "x") == 5);
		Press(play, input, Aster::Key::Left);
		Check(Value(play, "x") == 4);
		Press(play, input, Aster::Key::Up);
		Check(Value(play, "rotation") == 1);
		Press(play, input, Aster::Key::Z);
		Check(Value(play, "rotation") == 0);
		input.SetKey(Aster::Key::Left, true);
		for (int tick = 0; tick < 90; ++tick)
			play.Step();
		input.SetKey(Aster::Key::Left, false);
		play.Step();
		const auto leftEdge = Value(play, "x");
		Press(play, input, Aster::Key::Left);
		Check(Value(play, "x") == leftEdge && leftEdge <= 2);
		Press(play, input, Aster::Key::Up);
		for (auto entity : play.GetScene()->GetEntities())
			if (play.GetScene()->GetComponent<Aster::TagComponent>(entity).Tag.starts_with("BlockFall active "))
			{
				const auto position = play.GetScene()->GetComponent<Aster::TransformComponent>(entity).Position;
				Check(position.x >= -4.5f && position.x <= 4.5f && position.y >= -9.5f && position.y <= 9.5f);
			}
		Press(play, input, Aster::Key::R);
		input.SetKey(Aster::Key::S, true);
		for (int tick = 0; tick < 15; ++tick)
			play.Step();
		input.SetKey(Aster::Key::S, false);
		play.Step();
		Check(Value(play, "y") < 18 && Value(play, "score") > 0);
		Press(play, input, Aster::Key::R);
		Press(play, input, Aster::Key::P);
		const auto paused = Status(play);
		Check(paused.ends_with("state=paused"));
		input.SetKey(Aster::Key::Right, true);
		input.SetKey(Aster::Key::Space, true);
		for (int tick = 0; tick < 90; ++tick)
			play.Step();
		Check(Status(play) == paused && Count(play, "BlockFall cell ") == 0);
		input.SetKey(Aster::Key::Right, false);
		input.SetKey(Aster::Key::Space, false);
		Press(play, input, Aster::Key::P);
		input.SetFocused(false);
		const auto unfocused = Status(play);
		for (int tick = 0; tick < 90; ++tick)
			play.Step();
		Check(Status(play) == unfocused);
		input.SetFocused(true);
		Press(play, input, Aster::Key::Space);
		Check(Count(play, "BlockFall cell ") == 4 && Value(play, "score") > 0);
		Press(play, input, Aster::Key::R);
		Check(Count(play, "BlockFall cell ") == 0 && Value(play, "score") == 0 && Value(play, "x") == 4);
		std::set<char> firstBag;
		for (int piece = 0; piece < 30 && !Status(play).ends_with("state=over"); ++piece)
		{
			if (piece < 7)
			{
				const auto status = Status(play);
				firstBag.insert(status.at(status.find("piece=") + 6));
			}
			Press(play, input, Aster::Key::Space);
		}
		Check(firstBag.size() == 7);
		Check(Status(play).ends_with("state=over"));
		const auto over = Status(play);
		Press(play, input, Aster::Key::Space);
		Check(Status(play) == over);
		Press(play, input, Aster::Key::R);
		Check(Status(play).ends_with("state=playing") && Count(play, "BlockFall cell ") == 0);
		play.Stop();
		Check(project.GetDocument().Save() == baseline && project.GetDocument().GetRevision() == revision);
		for (int rows = 1; rows <= 4; ++rows)
			ClearRows(root, baseline, rows);
		for (const auto* mode : {"full", "duplicate", "negative", "mesh", "seed"})
			InvalidLevel(root, baseline, mode);
		std::cout << "BlockFall movement/rotation/pause/focus/drop/game-over/restart and isolated authoring passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
