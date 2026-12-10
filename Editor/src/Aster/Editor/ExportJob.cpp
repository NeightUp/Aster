#include "Aster/Editor/ExportJob.h"
#include "Aster/Core/JsonDocument.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/ExportPlan.h"
#include "Aster/Editor/ToolProcess.h"
#include <fstream>
#include <memory>
#include <regex>
#include <system_error>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace Aster
{
	namespace
	{
		class WorkDirectory
		{
		public:
			explicit WorkDirectory(const std::filesystem::path& path) : m_Path(path)
			{
				if (!std::filesystem::create_directory(m_Path))
					throw std::runtime_error("Cannot reserve export work directory");
				try
				{
					std::filesystem::permissions(m_Path, std::filesystem::perms::owner_all,
												 std::filesystem::perm_options::replace);
				}
				catch (...)
				{
					std::error_code ignored;
					std::filesystem::remove(m_Path, ignored); // Only the newly owned empty directory.
					throw;
				}
			}
			~WorkDirectory()
			{
				(void)Cleanup();
			}
			WorkDirectory(const WorkDirectory&) = delete;
			WorkDirectory& operator=(const WorkDirectory&) = delete;
			std::error_code Cleanup() noexcept
			{
				std::error_code error;
				if (!m_Owned)
					return error;
				try
				{
					for (int attempt = 0; attempt < 20; ++attempt)
					{
						std::filesystem::remove_all(m_Path, error);
						if (!error)
						{
							m_Owned = false;
							break;
						}
						std::this_thread::sleep_for(std::chrono::milliseconds(25));
					}
				}
				catch (...)
				{
					return std::make_error_code(std::errc::io_error);
				}
				return error;
			}

		private:
			std::filesystem::path m_Path;
			bool m_Owned = true;
		};
	}
	ExportTools LoadExportTools(const std::filesystem::path& configuration)
	{
		const auto location = std::filesystem::absolute(configuration).lexically_normal();
		const auto size = std::filesystem::file_size(location);
		if (size > 65536)
			throw std::invalid_argument("Export tool configuration exceeds 64 KiB");
		std::ifstream input(location, std::ios::binary);
		std::string text(static_cast<size_t>(size), '\0');
		if (!input || !input.read(text.data(), static_cast<std::streamsize>(size)) ||
			input.peek() != std::char_traits<char>::eof())
			throw std::runtime_error("Cannot read stable export tool configuration");
		const auto json = Detail::ParseJsonDocument(text, 65536);
		if (!json.is_object() || json.size() != 8 || json.value("format", "") != "aster.export.tools" ||
			!json.contains("version") || !json["version"].is_number_integer() || json["version"] != 1)
			throw std::invalid_argument("Invalid export tool configuration");
		return {PathFromUTF8(json.at("python").get<std::string>()),
				PathFromUTF8(json.at("cmake").get<std::string>()),
				PathFromUTF8(json.at("exporter").get<std::string>()),
				location.parent_path().parent_path() / PathFromUTF8(json.at("sceneTool").get<std::string>()),
				PathFromUTF8(json.at("buildDirectory").get<std::string>()),
				json.at("configuration").get<std::string>()};
	}
	ExportJobStatus ExportJob::GetStatus() const
	{
		std::lock_guard lock(m_Mutex);
		return m_Status;
	}
	bool ExportJob::Cancel(std::string_view expectedID)
	{
		std::lock_guard lock(m_Mutex);
		if (m_Status.ID.empty() || m_Status.ID != expectedID)
			throw std::invalid_argument("Export job identity changed; read its current status");
		if (m_Status.State != ExportJobState::Running)
			return false;
		m_Worker.request_stop();
		m_Status.Message = "Cancelling export";
		return true;
	}
	void ExportJob::Start(const ProjectDocument& project, const std::filesystem::path& recipe,
						  const std::filesystem::path& output, const ExportOptions& options)
	{
		if (GetStatus().State == ExportJobState::Running)
			throw std::logic_error("An export is already running");
		if (options.BundleIdentifier)
		{
			static const std::regex pattern("[A-Za-z][A-Za-z0-9-]*(\\.[A-Za-z0-9][A-Za-z0-9-]*)+");
			if (options.BundleIdentifier->size() > 255 || !std::regex_match(*options.BundleIdentifier, pattern))
				throw std::invalid_argument("Bundle identifier must use reverse-DNS ASCII letters, digits and hyphens");
		}
		if (options.BundleVersion)
		{
			static const std::regex pattern("[1-9][0-9]{0,3}\\.(0|[1-9][0-9]?)\\.(0|[1-9][0-9]?)");
			if (options.BundleVersion->size() > 10 || !std::regex_match(*options.BundleVersion, pattern))
				throw std::invalid_argument("Bundle version must have three numeric components: 1-9999.0-99.0-99");
		}
		(void)BuildExportPlanFromFile(project, recipe);
		for (const auto& path : {m_Tools.Python, m_Tools.CMake, m_Tools.Exporter, m_Tools.SceneTool})
			if (!path.is_absolute() || PathToUTF8(path).find('\0') != std::string::npos ||
				!std::filesystem::is_regular_file(path))
				throw std::invalid_argument("Export development tools are unavailable; rebuild AsterEditor");
		if (!m_Tools.BuildDirectory.is_absolute() || !std::filesystem::is_directory(m_Tools.BuildDirectory) ||
			(m_Tools.Configuration != "Debug" && m_Tools.Configuration != "Release" &&
			 m_Tools.Configuration != "RelWithDebInfo" && m_Tools.Configuration != "MinSizeRel"))
			throw std::invalid_argument("Invalid export build configuration");
		if (output.empty() || PathToUTF8(output).find('\0') != std::string::npos || output.filename().empty() ||
			output.extension() != ".zip")
			throw std::invalid_argument("Choose a new .zip file in an existing directory");
		const auto absolute = std::filesystem::absolute(output.is_absolute() ? output : project.GetRoot() / output);
		const auto destination = std::filesystem::canonical(absolute.parent_path()) / absolute.filename();
		if (std::filesystem::exists(std::filesystem::symlink_status(destination)))
			throw std::invalid_argument("Export destination already exists");
		const auto recipeFile = std::filesystem::absolute(recipe.is_absolute() ? recipe : project.GetRoot() / recipe);
		const auto projectFile = project.GetProjectFile();
		const auto tools = m_Tools;
		const auto id = UUID::Generate().ToString();
		const auto root = destination.parent_path() / (".aster-editor-export-" + id);
		if (m_Worker.joinable())
			m_Worker.join();
		const auto previous = GetStatus();
		{
			std::lock_guard lock(m_Mutex);
			m_Status = {ExportJobState::Running, id, "Installing runtime package", destination};
		}
		try
		{
			m_Worker = std::jthread(
				[this, tools, projectFile, recipeFile, destination, root, id, options](std::stop_token stop)
				{
					ExportJobStatus result{ExportJobState::Failed, id, {}, destination};
					std::unique_ptr<WorkDirectory> work;
					try
					{
						work = std::make_unique<WorkDirectory>(root);
						auto run =
							[&](const std::filesystem::path& executable, const std::vector<std::string>& arguments)
						{
							const auto process = RunToolProcess(executable, arguments, std::chrono::minutes(3), stop);
							if (process.Cancelled || process.TimedOut || process.ExitCode != 0)
								throw std::runtime_error(process.Cancelled	? "Export cancelled"
														 : process.TimedOut ? "Export tool timed out"
																			: "Export tool failed:\n" + process.Output);
						};
						run(tools.CMake,
							{"-E", "env", "--unset=DESTDIR", "--unset=CMAKE_INSTALL_MODE", "--",
							 PathToUTF8(tools.CMake), "--install", PathToUTF8(tools.BuildDirectory), "--config",
							 tools.Configuration, "--prefix", PathToUTF8(root / "sdk"), "--component", "AsterRuntime"});
						{
							std::lock_guard lock(m_Mutex);
							m_Status.Message = "Validating and packaging saved game files";
						}
						std::vector<std::string> arguments = {PathToUTF8(tools.Exporter),
															  "create",
															  "--scene-tool",
															  PathToUTF8(tools.SceneTool),
															  "--runtime-install",
															  PathToUTF8(root / "sdk"),
															  "--project",
															  PathToUTF8(projectFile),
															  "--recipe",
															  PathToUTF8(recipeFile)};
						if (options.BundleIdentifier)
							arguments.insert(arguments.end(), {"--bundle-id", *options.BundleIdentifier});
						if (options.BundleVersion)
							arguments.insert(arguments.end(), {"--bundle-version", *options.BundleVersion});
						arguments.insert(arguments.end(), {"--output", PathToUTF8(root / "Game.zip")});
						run(tools.Python, arguments);
						if (stop.stop_requested())
							throw std::runtime_error("Export cancelled");
#ifdef _WIN32
						if (!MoveFileW((root / "Game.zip").c_str(), destination.c_str()))
							throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
													"Cannot publish game ZIP");
#else
						std::filesystem::create_hard_link(root / "Game.zip", destination);
#endif
						result.State = ExportJobState::Succeeded;
						result.Message = "Game ZIP exported and verified";
					}
					catch (const std::exception& error)
					{
						result.State = stop.stop_requested() ? ExportJobState::Cancelled : ExportJobState::Failed;
						result.Message = error.what();
					}
					if (work)
					{
						if (const auto error = work->Cleanup())
							result.Message += "; temporary cleanup failed: " + error.message();
					}
					std::lock_guard lock(m_Mutex);
					m_Status = std::move(result);
				});
		}
		catch (...)
		{
			std::lock_guard lock(m_Mutex);
			m_Status = previous;
			throw;
		}
	}
}
