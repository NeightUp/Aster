#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/AgentController.h"
#include "Aster/Editor/ExportJob.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <source_location>
#include <vector>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Export job check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected export job rejection");
	}
	void Write(const std::filesystem::path& path, std::string_view bytes)
	{
		std::ofstream output(path, std::ios::binary);
		output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
		output.close();
		Check(static_cast<bool>(output));
	}
	Aster::ExportJobStatus Wait(Aster::ExportJob& job)
	{
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
		for (;;)
		{
			auto status = job.GetStatus();
			if (status.State != Aster::ExportJobState::Running)
				return status;
			Check(std::chrono::steady_clock::now() < deadline);
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
	}
}
int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		if (arguments.size() > 1 && arguments[1] == "-E")
		{
			Check(arguments.size() == 15 && arguments[2] == "env" && arguments[3] == "--unset=DESTDIR" &&
				  arguments[4] == "--unset=CMAKE_INSTALL_MODE" && arguments[5] == "--" && arguments[7] == "--install" &&
				  arguments[11] == "--prefix");
			const auto sdk = Aster::PathFromUTF8(arguments[12]);
			std::filesystem::create_directory(sdk);
			Write(sdk / "owned-sdk-fixture", "sdk");
			return 0;
		}
		if (arguments.size() > 2 && arguments[2] == "create")
		{
			const auto mode = Aster::PathFromUTF8(arguments[1]).filename();
			if (mode == "fail")
			{
				Write(Aster::PathFromUTF8(arguments.back()), "partial package");
				std::cerr << "intentional tool failure\xFF";
				return 7;
			}
			if (mode == "wait")
			{
				Write(Aster::PathFromUTF8(arguments[1]).parent_path() / "waiting", "ready");
				std::this_thread::sleep_for(std::chrono::seconds(30));
				return 0;
			}
			if (mode == "race")
			{
				const auto parent = Aster::PathFromUTF8(arguments[1]).parent_path();
				Write(parent / "race-ready", "ready");
				while (!std::filesystem::exists(parent / "resume"))
					std::this_thread::sleep_for(std::chrono::milliseconds(5));
			}
			Check(arguments[arguments.size() - 2] == "--output");
			Write(Aster::PathFromUTF8(arguments.back()),
				  mode == "options" ? nlohmann::json(arguments).dump()
									: "opaque package fixture; real packager tested separately");
			return 0;
		}
		Check(arguments.size() == 2);
		const auto root =
			std::filesystem::absolute(Aster::PathFromUTF8(arguments[1])) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root);
		Aster::ProjectDocument project;
		project.Create(root / "Game", "Export job test");
		const auto snapshot = project.GetDocument().Save();
		const auto revision = project.GetDocument().GetRevision();
		const auto executable = std::filesystem::absolute(Aster::PathFromUTF8(arguments[0]));
		for (const char* name : {"success", "fail", "wait", "race", "options"})
			Write(root / name, "exporter fixture");
		Aster::ExportTools tools{executable, executable, root / "success", executable, root, "Debug"};
		std::filesystem::create_directory(root / "Resources");
		const auto configuration = root / "Resources/ExportTools.json";
		nlohmann::json configured = {{"format", "aster.export.tools"},
									 {"version", 1},
									 {"python", Aster::PathToUTF8(executable)},
									 {"cmake", Aster::PathToUTF8(executable)},
									 {"exporter", Aster::PathToUTF8(root / "success")},
									 {"sceneTool", "SceneTool"},
									 {"buildDirectory", Aster::PathToUTF8(root)},
									 {"configuration", "Debug"}};
		Write(configuration, configured.dump());
		const auto loaded = Aster::LoadExportTools(configuration);
		Check(loaded.Python == executable && loaded.SceneTool == root / "SceneTool" && loaded.BuildDirectory == root);
		Check(Aster::LoadExportTools(std::filesystem::relative(configuration)).SceneTool == root / "SceneTool");
		configured["unknown"] = true;
		Write(configuration, configured.dump());
		Reject([&] { Aster::LoadExportTools(configuration); });
		Write(configuration, std::string(65537, ' '));
		Reject([&] { Aster::LoadExportTools(configuration); });
		Aster::ExportJob job(tools);
		Check(job.GetStatus().State == Aster::ExportJobState::Idle);
		Reject([&] { job.Cancel("stale"); });
		job.Start(project, "Game.asterexport", root / "Game.zip");
		const auto completed = Wait(job);
		Check(completed.State == Aster::ExportJobState::Succeeded &&
			  std::filesystem::is_regular_file(completed.Output));
		Check(!std::filesystem::exists(root / (".aster-editor-export-" + completed.ID)));
		Check(!job.Cancel(completed.ID));
		std::string selection;
		Aster::AgentController controller(project, selection, {}, &job);
		auto call = [&](Aster::AgentController& agent, std::string_view method,
						nlohmann::json params = nlohmann::json::object())
		{
			return nlohmann::json::parse(agent.Execute(
				nlohmann::json{{"version", 1}, {"id", "export-test"}, {"method", method}, {"params", std::move(params)}}
					.dump()));
		};
		Check(call(controller, "export.status")["result"]["jobID"] == completed.ID);
		Check(call(controller, "export.start",
				   {{"expectedRevision", Aster::UUID::Generate().ToString()},
					{"recipePath", "Game.asterexport"},
					{"outputPath", "Never.zip"}})["error"]["code"] == "stale_revision");
		Check(call(controller, "export.cancel",
				   {{"expectedRevision", revision.ToString()},
					{"expectedJobID", Aster::UUID::Generate().ToString()}})["error"]["code"] == "stale_export_job");
		Check(call(controller, "export.cancel",
				   {{"expectedRevision", revision.ToString()}, {"expectedJobID", completed.ID}})["result"]["state"] ==
			  "succeeded");
		Reject([&] { job.Start(project, "Game.asterexport", root / "Game.zip"); });
		Reject([&] { job.Start(project, "Missing", root / "Missing.zip"); });
		Reject([&] { job.Start(project, "Game.asterexport", root / "Bad.bin"); });
		Check(job.GetStatus().ID == completed.ID);
		job.Start(project, "Game.asterexport", "Relative.zip");
		const auto relative = Wait(job);
		Check(relative.State == Aster::ExportJobState::Succeeded &&
			  relative.Output == project.GetRoot() / "Relative.zip" && relative.ID != completed.ID);
		for (const std::string invalid : {"", "single", "com..Game", "com.example/game", "com.example. Bad"})
			Reject([&] { job.Start(project, "Game.asterexport", root / "Invalid.zip", {invalid, {}}); });
		for (const std::string invalid : {"", "0.0.0", "1", "1.2", "1.2.3.4", "10000.0.0", "1.100.0", "1.01.0"})
			Reject([&] { job.Start(project, "Game.asterexport", root / "Invalid.zip", {{}, invalid}); });
		Reject([&] { job.Start(project, "Game.asterexport", root / "Invalid.zip", {std::string(256, 'a'), {}}); });
		Reject([&] { job.Start(project, "Game.asterexport", root / "Invalid.zip", {"com.\xE4\xB8\xAD", {}}); });
		Reject([&] { job.Start(project, "Game.asterexport", root / "Invalid.zip", {std::string("com.A\0B", 7), {}}); });
		Check(job.GetStatus().ID == relative.ID && !std::filesystem::exists(root / "Invalid.zip"));
		for (const auto& invalid :
			 {nlohmann::json(nullptr), nlohmann::json(true), nlohmann::json(1), nlohmann::json("")})
			for (const char* field : {"bundleIdentifier", "bundleVersion"})
				Check(call(controller, "export.start",
						   {{"expectedRevision", revision.ToString()},
							{"recipePath", "Game.asterexport"},
							{"outputPath", "Invalid.zip"},
							{field, invalid}})["error"]["code"] == "invalid_params");
		Check(job.GetStatus().ID == relative.ID);
		tools.Exporter = root / "options";
		Aster::ExportJob configuredJob(tools);
		Aster::ExportOptions options{"com.example.Owned", "9999.99.99"};
		configuredJob.Start(project, "Game.asterexport", root / "Options.zip", options);
		options.BundleIdentifier = "changed.after.start";
		options.BundleVersion = "2.0.0";
		Check(Wait(configuredJob).State == Aster::ExportJobState::Succeeded);
		auto readArguments = [&](const std::filesystem::path& path)
		{
			std::ifstream input(path, std::ios::binary);
			return nlohmann::json::parse(input).get<std::vector<std::string>>();
		};
		auto optionValue = [](const std::vector<std::string>& toolArguments, std::string_view flag)
		{
			const auto found = std::find(toolArguments.begin(), toolArguments.end(), flag);
			Check(found != toolArguments.end() && std::next(found) != toolArguments.end());
			return *std::next(found);
		};
		const auto owned = readArguments(root / "Options.zip");
		Check(optionValue(owned, "--bundle-id") == "com.example.Owned" &&
			  optionValue(owned, "--bundle-version") == "9999.99.99");
		configuredJob.Start(project, "Game.asterexport", root / "IdentifierOnly.zip",
							{"a." + std::string(253, 'b'), {}});
		Check(Wait(configuredJob).State == Aster::ExportJobState::Succeeded);
		const auto identifierOnly = readArguments(root / "IdentifierOnly.zip");
		Check(optionValue(identifierOnly, "--bundle-id").size() == 255 &&
			  std::find(identifierOnly.begin(), identifierOnly.end(), "--bundle-version") == identifierOnly.end());
		configuredJob.Start(project, "Game.asterexport", root / "VersionOnly.zip", {{}, "1.0.0"});
		Check(Wait(configuredJob).State == Aster::ExportJobState::Succeeded);
		const auto versionOnly = readArguments(root / "VersionOnly.zip");
		Check(optionValue(versionOnly, "--bundle-version") == "1.0.0" &&
			  std::find(versionOnly.begin(), versionOnly.end(), "--bundle-id") == versionOnly.end());
		Aster::AgentController configuredController(project, selection, {}, &configuredJob);
		Check(call(configuredController, "export.start",
				   {{"expectedRevision", revision.ToString()},
					{"recipePath", "Game.asterexport"},
					{"outputPath", "AgentOptions.zip"},
					{"bundleIdentifier", "com.example.Agent"},
					{"bundleVersion", "42.7.9"}})["ok"] == true);
		Check(Wait(configuredJob).State == Aster::ExportJobState::Succeeded);
		const auto agentArguments = readArguments(project.GetRoot() / "AgentOptions.zip");
		Check(optionValue(agentArguments, "--bundle-id") == "com.example.Agent" &&
			  optionValue(agentArguments, "--bundle-version") == "42.7.9");
		tools.Exporter = root / "fail";
		Aster::ExportJob failing(tools);
		failing.Start(project, "Game.asterexport", root / "Failed.zip");
		const auto failed = Wait(failing);
		Check(failed.State == Aster::ExportJobState::Failed &&
			  failed.Message.find("intentional tool failure") != std::string::npos);
		Check(!std::filesystem::exists(failed.Output) &&
			  !std::filesystem::exists(root / (".aster-editor-export-" + failed.ID)));
		Aster::AgentController failedController(project, selection, {}, &failing);
		const auto failedStatus = call(failedController, "export.status");
		Check(failedStatus["ok"] == true && failedStatus["result"]["state"] == "failed" &&
			  failedStatus["result"]["message"].get<std::string>().find("\xEF\xBF\xBD") != std::string::npos);
		tools.Exporter = root / "race";
		Aster::ExportJob racing(tools);
		racing.Start(project, "Game.asterexport", root / "Raced.zip");
		const auto raceDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
		while (!std::filesystem::exists(root / "race-ready"))
		{
			Check(std::chrono::steady_clock::now() < raceDeadline);
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		Write(root / "Raced.zip", "existing user file");
		Write(root / "resume", "resume");
		const auto raced = Wait(racing);
		std::ifstream preserved(root / "Raced.zip", std::ios::binary);
		const std::string existing((std::istreambuf_iterator<char>(preserved)), {});
		Check(raced.State == Aster::ExportJobState::Failed && existing == "existing user file" &&
			  !std::filesystem::exists(root / (".aster-editor-export-" + raced.ID)));
		tools.Exporter = root / "wait";
		Aster::ExportJob cancelling(tools);
		cancelling.Start(project, "Game.asterexport", root / "Cancelled.zip");
		const auto waitDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
		while (!std::filesystem::exists(root / "waiting"))
		{
			Check(std::chrono::steady_clock::now() < waitDeadline);
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		const auto running = cancelling.GetStatus();
		int navigations = 0;
		Aster::AgentActions actions;
		actions.NavigateViewport = [&](glm::vec2, glm::vec2, float)
		{
			++navigations;
			return "{}";
		};
		Aster::AgentController busyController(project, selection, std::move(actions), &cancelling);
		Check(call(busyController, "editor.status")["result"]["busy"] == true);
		Check(call(busyController, "project.save", {{"expectedRevision", revision.ToString()}})["error"]["code"] ==
			  "busy");
		Check(call(busyController, "play.start",
				   {{"expectedRevision", revision.ToString()},
					{"expectedPlayRevision", Aster::UUID::Generate().ToString()}})["error"]["code"] == "busy");
		Check(call(busyController, "viewport.navigate",
				   {{"expectedRevision", revision.ToString()}, {"orbit", {10, 5}}})["error"]["code"] == "busy");
		Check(navigations == 0);
		Check(call(busyController, "entity.duplicate",
				   {{"expectedRevision", revision.ToString()},
					{"entity", project.GetDocument()
								   .GetScene()
								   .GetUUID(project.GetDocument().GetScene().GetEntities()[0])
								   .ToString()}})["error"]["code"] == "busy");
		Reject([&] { cancelling.Start(project, "Game.asterexport", root / "Second.zip"); });
		Reject([&] { cancelling.Cancel("stale"); });
		Check(call(busyController, "export.cancel",
				   {{"expectedRevision", revision.ToString()}, {"expectedJobID", running.ID}})["ok"] == true);
		Check(Wait(cancelling).State == Aster::ExportJobState::Cancelled);
		Check(call(busyController, "viewport.navigate", {{"expectedRevision", revision.ToString()}})["ok"] == true &&
			  navigations == 1);
		Check(!std::filesystem::exists(running.Output) &&
			  !std::filesystem::exists(root / (".aster-editor-export-" + running.ID)));
		std::string destroyedID;
		{
			Aster::ExportJob destroyed(tools);
			destroyed.Start(project, "Game.asterexport", root / "Destroyed.zip");
			destroyedID = destroyed.GetStatus().ID;
		}
		Check(!std::filesystem::exists(root / "Destroyed.zip") &&
			  !std::filesystem::exists(root / (".aster-editor-export-" + destroyedID)));
		Check(project.GetDocument().Save() == snapshot && project.GetDocument().GetRevision() == revision &&
			  !project.IsModified() && !project.GetDocument().CanUndo());
		std::cout << "Export job publication, failure, cancellation, identity, cleanup and scene isolation passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
