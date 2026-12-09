#include "Aster/Assets/AssetPath.h"
#include "Aster/Core/UUID.h"
#include "Aster/Editor/ExportPlan.h"
#include "Aster/Editor/ProjectDocument.h"
#include "Aster/Scene/SceneCamera.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>
#include <stdexcept>
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Project check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected project input rejection");
	}
	void Write(const std::filesystem::path& path, std::string_view bytes)
	{
		std::ofstream output(path, std::ios::binary | std::ios::trunc);
		output << bytes;
		output.close();
		if (!output)
			throw std::runtime_error("Cannot write project fixture");
	}
}

int main(int argc, char** argv)
{
	try
	{
		if (argc != 2)
			throw std::invalid_argument("Expected scratch output directory");
		const auto root = std::filesystem::absolute(argv[1]) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root / "Scenes");
		{
			Aster::ProjectDocument created;
			const auto directory = root / std::filesystem::path(u8"new-project-\u00e9");
			for (const auto& invalid : {std::string{}, std::string(257, 'a'), std::string("bad\nname"),
										std::string("bad\0name", 8), std::string("\xFF")})
			{
				Reject([&] { created.Create(directory, invalid); });
				Check(!std::filesystem::exists(directory) && !created.IsOpen());
			}
			Reject([&] { created.Create(root / "missing/child", "Game"); });
			created.GetDocument().BeginTransaction();
			Reject([&] { created.Create(directory, "Game", true); });
			created.GetDocument().CancelTransaction();
			created.Create(directory, "Game \xC3\xA9");
			Check(created.IsOpen() && !created.IsModified() && created.GetName() == "Game \xC3\xA9");
			Check(created.GetDocument().GetScene().GetEntityCount() == 1 && !created.GetDocument().CanUndo());
			auto camera = Aster::GetSceneCamera(created.GetDocument().GetScene());
			Check(camera && camera->Transform.Position == glm::vec3(0, 0, 5));
			std::ifstream recipe(directory / "Game.asterexport");
			std::string recipeText((std::istreambuf_iterator<char>(recipe)), {});
			Check(Aster::BuildExportPlan(created, recipeText).Files == std::vector<std::string>{"Main.aster.json"});
			const auto snapshot = created.GetDocument().Save();
			const auto revision = created.GetDocument().GetRevision();
			Reject([&] { created.Create(directory, "Overwrite", true); });
			Check(created.GetDocument().Save() == snapshot && created.GetDocument().GetRevision() == revision);
			Write(root / "existing-file", "sentinel");
			Reject([&] { created.Create(root / "existing-file", "Game"); });
			Check(std::filesystem::file_size(root / "existing-file") == 8);
			std::filesystem::create_directory(root / "existing-directory");
			Write(root / "existing-directory/sentinel", "sentinel");
			Reject([&] { created.Create(root / "existing-directory", "Game"); });
			Check(std::filesystem::file_size(root / "existing-directory/sentinel") == 8);
			created.GetDocument().Apply(nlohmann::json{
				{"format", "aster.commands"},
				{"version", 1},
				{"patch",
				 nlohmann::json::array(
					 {{{"op", "replace"}, {"path", "/entities/0/components/Tag/name"}, {"value", "Unsaved"}}})}}
											.dump());
			Reject([&] { created.Create(root / "discarded", "New"); });
			Check(!std::filesystem::exists(root / "discarded") && created.IsModified());
			created.Create(root / "discarded", "New", true);
			Check(!created.IsModified() && created.GetName() == "New" && !created.GetDocument().CanUndo());
#ifndef _WIN32
			if (geteuid() != 0)
			{
				struct UmaskGuard
				{
					mode_t Previous = umask(0777);
					~UmaskGuard()
					{
						umask(Previous);
					}
				} guard;
				Reject([&] { created.Create(root / "unwritable", "Game"); });
				Check(!std::filesystem::exists(root / "unwritable") && created.GetName() == "New");
			}
#endif
		}
		Aster::Scene scene;
		scene.CreateEntity("Original");
		const auto original = Aster::SceneSerializer::Serialize(scene);
		Write(root / "Scenes/Main.json", original);
		nlohmann::json manifest{
			{"format", "aster.project"}, {"version", 1}, {"name", "Test"}, {"startScene", "Scenes/Main.json"}};
		Write(root / "Test.asterproject", manifest.dump());
		Aster::ProjectDocument project;
		Reject([&] { project.SaveScene(); });
		Reject([&] { project.ResolveAsset("Scenes/Main.json"); });
		project.Open(root / "Test.asterproject");
		Check(project.IsOpen() && !project.IsModified() && project.GetName() == "Test");
		Check(project.GetRoot() == std::filesystem::canonical(root));
		project.GetDocument().BeginTransaction();
		Reject([&] { project.SaveScene(); });
		Reject([&] { project.Open(root / "Test.asterproject"); });
		Check(project.GetDocument().CancelTransaction() && !project.IsModified());
		Check(project.ResolveAsset("Scenes/Main.json") == std::filesystem::canonical(root / "Scenes/Main.json"));
		auto& document = project.GetDocument();
		const auto command =
			nlohmann::json{
				{"format", "aster.commands"},
				{"version", 1},
				{"patch", nlohmann::json::array(
							  {{{"op", "replace"}, {"path", "/entities/0/components/Tag/name"}, {"value", "Edited"}}})}}
				.dump();
		Check(document.Apply(command) && project.IsModified());
		Check(document.Undo() && !project.IsModified());
		Check(document.Redo() && project.IsModified());
		project.SaveScene();
		Check(!project.IsModified() && document.CanUndo());
		Aster::ProjectDocument reopened;
		reopened.Open(root / "Test.asterproject");
		Check(reopened.GetDocument().Save() == document.Save());
		Check(document.Undo() && project.IsModified());
		Write(root / "Scenes/Main.json", "external change");
		Reject([&] { project.SaveScene(); });
		Check(project.IsModified());
		Reject([&] { project.Open(root / "Test.asterproject"); });
		Check(project.GetName() == "Test" && document.Save() == original);
		Write(root / "Scenes/Main.json", original);
		for (const char* path : {"", "/absolute", "../outside", "Scenes/../Main.json", "Scenes//Main.json", "C:/file",
								 "a\\b", "a/CON.txt", "a/lpt9", "a/trailing.", "a/trailing ", "a/question?", "a/pipe|"})
			Reject([&] { Aster::ValidateAssetPath(path); });
		Reject([&] { Aster::ValidateAssetPath(std::string("a\0b", 3)); });
		Aster::ValidateAssetPath("Assets/ordinary mesh.glb");
		Aster::ValidateAssetPath("Assets/COM10.glb");
		Reject([&] { Aster::ValidateAssetPath("Assets/CON .txt"); });
		Reject([&] { Aster::ValidateAssetPath("Assets/CONOUT$"); });
		Reject([&] { Aster::ValidateAssetPath("Assets/COM\xC2\xB9.txt"); });
		Write(root / "TooLarge.asterproject", std::string(1024 * 1024 + 1, ' '));
		Reject([&] { project.Open(root / "TooLarge.asterproject"); });
		Check(project.GetName() == "Test");
		Reject([&] { project.Open(root); });
		for (const auto& entry : std::filesystem::directory_iterator(root))
			Check(!entry.path().filename().string().starts_with(".aster-write-"));
		for (const auto& entry : std::filesystem::directory_iterator(root / "Scenes"))
			Check(!entry.path().filename().string().starts_with(".aster-write-"));
		for (const auto& bad :
			 {nlohmann::json{
				  {"format", "aster.project"}, {"version", 2}, {"name", "Bad"}, {"startScene", "Scenes/Main.json"}},
			  nlohmann::json{
				  {"format", "aster.project"}, {"version", 1}, {"name", "Bad"}, {"startScene", "../outside.json"}}})
		{
			Write(root / "Bad.asterproject", bad.dump());
			Reject([&] { project.Open(root / "Bad.asterproject"); });
			Check(project.GetName() == "Test");
		}
		Write(root / "Bad.asterproject", "{\"format\":\"aster.project\",\"format\":\"aster.project\"}");
		Reject([&] { project.Open(root / "Bad.asterproject"); });
#ifndef _WIN32
		const auto pipe = root / "Pipe.asterproject";
		Check(mkfifo(pipe.c_str(), 0600) == 0);
		Reject([&] { project.Open(pipe); });
		const auto outside = root.parent_path() / ("outside-" + Aster::UUID::Generate().ToString() + ".json");
		Write(outside, original);
		std::filesystem::create_symlink(outside, root / "Escape.json");
		Reject([&] { project.ResolveAsset("Escape.json"); });
		std::filesystem::remove(outside);
#endif
		std::cout << "Project checks passed; scratch: " << root << '\n';
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
