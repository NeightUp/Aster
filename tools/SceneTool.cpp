#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/ExportPlan.h"
#include "Aster/Editor/ProjectDocument.h"
#include "Aster/Editor/SceneDocument.h"
#include "Aster/Runtime/GamePackage.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace
{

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
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		if (arguments.size() < 2)
			throw std::invalid_argument(
				"Usage: AsterSceneTool new | validate/inspect/normalize <scene> | apply "
				"<scene> <commands> | create-project <directory> <name> | export-plan <project> <recipe>");
		std::string command = arguments[1];
		if (command == "create-project" && arguments.size() == 4)
		{
			Aster::ProjectDocument project;
			project.Create(Aster::PathFromUTF8(arguments[2]), arguments[3]);
			std::cout << Json{{"format", "aster.result"},
							  {"version", 1},
							  {"ok", true},
							  {"project", Aster::PathToUTF8(project.GetProjectFile())},
							  {"name", project.GetName()}}
							 .dump()
					  << '\n';
			return 0;
		}
		if (command == "check-game" && arguments.size() == 3)
		{
			const auto game = Aster::LoadGamePackage(Aster::PathFromUTF8(arguments[2]));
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
		if (command == "export-plan" && arguments.size() == 4)
		{
			Aster::ProjectDocument project;
			project.Open(Aster::PathFromUTF8(arguments[2]));
			// CLI recipe paths retain their process-relative meaning.
			const auto plan =
				Aster::BuildExportPlanFromFile(project, std::filesystem::absolute(Aster::PathFromUTF8(arguments[3])));
			std::cout << Json{{"format", "aster.export.plan"},	  {"version", 1},		 {"name", plan.Name},
							  {"startScene", plan.StartScene},	  {"files", plan.Files}, {"scenes", plan.Scenes},
							  {"payloadBytes", plan.PayloadBytes}}
							 .dump(2)
					  << '\n';
			return 0;
		}
		Aster::SceneDocument document;
		if (command == "new" && arguments.size() == 2)
		{
			std::cout << document.Save();
			return 0;
		}
		if (arguments.size() != (command == "apply" ? size_t{4} : size_t{3}))
			throw std::invalid_argument("Incorrect command argument count");
		if (command != "validate" && command != "inspect" && command != "normalize" && command != "apply")
			throw std::invalid_argument("Unknown command: " + command);
		document.Load(ReadDocument(Aster::PathFromUTF8(arguments[2])));
		if (command == "apply")
			document.Apply(ReadDocument(Aster::PathFromUTF8(arguments[3])));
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
			const auto snapshot = Json::parse(document.Save());
			result["entities"] = Json::array();
			for (const auto& entity : snapshot.at("entities"))
			{
				const auto& components = entity.at("components");
				Json record = {{"id", entity.at("id")}, {"components", Json::array()}};
				for (const auto& [name, value] : components.items())
				{
					(void)value;
					record["components"].push_back(name);
				}
				if (components.contains("Tag"))
					record["name"] = components.at("Tag").at("name");
				result["entities"].push_back(std::move(record));
			}
		}
		std::cout << result.dump(2) << '\n';
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << Json({{"format", "aster.result"}, {"version", 1}, {"ok", false}, {"error", error.what()}})
						 .dump(-1, ' ', false, Json::error_handler_t::replace)
				  << '\n';
		return 1;
	}
}
