#include "Aster/Editor/ExportPlan.h"
#include "Aster/Editor/SceneDocument.h"
#include "Aster/Runtime/GamePackage.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/MeshRendererComponent.h"
#include "Aster/Scene/TransformComponent.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace
{

	std::string PathText(const std::filesystem::path& path)
	{
		std::string text;
		for (char8_t byte : path.generic_u8string())
			text.push_back(static_cast<char>(byte));
		return text;
	}

	std::string ReadDocument(const std::filesystem::path& path)
	{
		auto size = std::filesystem::file_size(path);
		if (size > Aster::SceneSerializer::MaxDocumentBytes)
			throw std::invalid_argument("Input file exceeds document size limit");
		std::ifstream input(path, std::ios::binary);
		if (!input)
			throw std::runtime_error("Cannot open input file: " + path.string());
		std::string document(static_cast<size_t>(size), '\0');
		if (!input.read(document.data(), static_cast<std::streamsize>(size)) ||
			input.peek() != std::char_traits<char>::eof())
			throw std::runtime_error("Input file could not be read completely or changed during read");
		return document;
	}

}

int main(int argc, char** argv)
{
	using Json = nlohmann::json;
	try
	{
		if (argc < 2)
			throw std::invalid_argument(
				"Usage: AsterSceneTool new | validate/inspect/normalize <scene> | apply "
				"<scene> <commands> | create-project <directory> <name> | export-plan <project> <recipe>");
		std::string command = argv[1];
		if (command == "create-project" && argc == 4)
		{
			Aster::ProjectDocument project;
			project.Create(argv[2], argv[3]);
			std::cout << Json{{"format", "aster.result"},
							  {"version", 1},
							  {"ok", true},
							  {"project", PathText(project.GetProjectFile())},
							  {"name", project.GetName()}}
							 .dump()
					  << '\n';
			return 0;
		}
		if (command == "check-game" && argc == 3)
		{
			const auto game = Aster::LoadGamePackage(argv[2]);
			Aster::SceneDocument document;
			document.Load(ReadDocument(game.SceneFile));
			std::cout << Json{{"format", "aster.game.check"},
							  {"version", 1},
							  {"ok", true},
							  {"name", game.Name},
							  {"entityCount", document.GetScene().GetEntityCount()}}
							 .dump()
					  << '\n';
			return 0;
		}
		if (command == "export-plan" && argc == 4)
		{
			Aster::ProjectDocument project;
			project.Open(argv[2]);
			const auto plan = Aster::BuildExportPlan(project, ReadDocument(argv[3]));
			std::cout << Json{{"format", "aster.export.plan"},	  {"version", 1},		 {"name", plan.Name},
							  {"startScene", plan.StartScene},	  {"files", plan.Files}, {"scenes", plan.Scenes},
							  {"payloadBytes", plan.PayloadBytes}}
							 .dump(2)
					  << '\n';
			return 0;
		}
		Aster::SceneDocument document;
		if (command == "new" && argc == 2)
		{
			std::cout << document.Save();
			return 0;
		}
		if (argc != (command == "apply" ? 4 : 3))
			throw std::invalid_argument("Incorrect command argument count");
		if (command != "validate" && command != "inspect" && command != "normalize" && command != "apply")
			throw std::invalid_argument("Unknown command: " + command);
		document.Load(ReadDocument(argv[2]));
		if (command == "apply")
			document.Apply(ReadDocument(argv[3]));
		if (command == "normalize" || command == "apply")
		{
			std::cout << document.Save();
			return 0;
		}
		const auto& scene = document.GetScene();
		Json result = {
			{"format", "aster.result"}, {"version", 1}, {"ok", true}, {"entityCount", scene.GetEntityCount()}};
		if (command == "inspect")
		{
			result["entities"] = Json::array();
			for (auto entity : scene.GetEntities())
			{
				Json record = {{"id", scene.GetUUID(entity).ToString()}, {"components", Json::array()}};
				if (scene.HasComponent<Aster::TagComponent>(entity))
				{
					record["name"] = scene.GetComponent<Aster::TagComponent>(entity).Tag;
					record["components"].push_back("Tag");
				}
				if (scene.HasComponent<Aster::TransformComponent>(entity))
					record["components"].push_back("Transform");
				if (scene.HasComponent<Aster::CameraComponent>(entity))
					record["components"].push_back("Camera");
				if (scene.HasComponent<Aster::MeshRendererComponent>(entity))
					record["components"].push_back("MeshRenderer");
				result["entities"].push_back(std::move(record));
			}
		}
		std::cout << result.dump(2) << '\n';
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << Json({{"format", "aster.result"}, {"version", 1}, {"ok", false}, {"error", error.what()}}).dump()
				  << '\n';
		return 1;
	}
}
