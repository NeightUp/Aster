#include "Aster/Audio/AudioSourceComponent.h"
#include "Aster/Core/CommandLine.h"
#include "Aster/Core/ExecutablePath.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/AgentController.h"
#include "Aster/Editor/AgentServer.h"
#include "Aster/Editor/AssetBrowser.h"
#include "Aster/Editor/EditorApplication.h"
#include "Aster/Editor/EditorChrome.h"
#include "Aster/Editor/EditorLayout.h"
#include "Aster/Editor/EditorSceneSnapshot.h"
#include "Aster/Editor/EditorWorkspace.h"
#include "Aster/Editor/ExportJob.h"
#include "Aster/Editor/ExportPreview.h"
#include "Aster/Editor/GameplayFocus.h"
#include "Aster/Editor/GuiRenderer.h"
#include "Aster/Editor/HierarchyPanel.h"
#include "Aster/Editor/InspectorSections.h"
#include "Aster/Editor/NativeProjectDialogs.h"
#include "Aster/Editor/PlaySession.h"
#include "Aster/Editor/ProjectDocument.h"
#include "Aster/Editor/RecentProjects.h"
#include "Aster/Editor/SceneDocument.h"
#include "Aster/Editor/SceneViewport.h"
#include "Aster/Editor/TextWidgets.h"
#include "Aster/Editor/TransformGizmo.h"
#include "Aster/Editor/ViewportImage.h"
#include "Aster/Editor/ViewportTools.h"
#include "Aster/Physics/PhysicsComponents.h"
#include "Aster/Platform/Window.h"
#include "Aster/Renderer/VulkanContext.h"
#include "Aster/Scene/CameraComponent.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <imgui_impl_glfw.h>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{
	bool WantsEditorConsole(const std::vector<std::string>& arguments)
	{
		for (size_t index = 1; index < arguments.size(); ++index)
		{
			if (arguments[index] == "--project" || arguments[index] == "--agent-port")
				++index; // Option values are not standalone console flags.
			else if (arguments[index] == "--console")
				return true;
		}
		return false;
	}
	std::string ReadAgentToken()
	{
#ifdef _MSC_VER
		char* value = nullptr;
		size_t size = 0;
		if (_dupenv_s(&value, &size, "ASTER_AGENT_TOKEN") != 0)
			throw std::runtime_error("Cannot read agent token environment");
		const std::unique_ptr<char, decltype(&std::free)> owner(value, &std::free);
		return value ? value : "";
#else
		const char* value = std::getenv("ASTER_AGENT_TOKEN");
		return value ? value : "";
#endif
	}
	class GuiSession
	{
	public:
		GuiSession(GLFWwindow* window, bool rememberLayout)
		{
			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			try
			{
				ImGui::GetIO().IniFilename = nullptr;
				ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;
				const auto path =
					Aster::GetExecutablePath().parent_path() / "EditorResources/NotoSansCJKsc-Regular.otf";
				if (!std::filesystem::is_regular_file(path))
					throw std::runtime_error("Editor font is missing; rebuild the AsterEditor target");
				std::ifstream input(path, std::ios::binary | std::ios::ate);
				const auto size = input.tellg();
				if (size <= 0 || size > 32 * 1024 * 1024)
					throw std::runtime_error("Editor font exceeds its size limit or cannot be read");
				m_FontData.resize(static_cast<size_t>(size));
				input.seekg(0);
				if (!input.read(reinterpret_cast<char*>(m_FontData.data()),
								static_cast<std::streamsize>(m_FontData.size())) ||
					input.peek() != std::char_traits<char>::eof())
					throw std::runtime_error("Cannot read a stable editor font");
				ImFontConfig configuration;
				configuration.FontDataOwnedByAtlas = false;
				if (!ImGui::GetIO().Fonts->AddFontFromMemoryTTF(m_FontData.data(), static_cast<int>(m_FontData.size()),
																14.0f, &configuration))
					throw std::runtime_error("Cannot load the bundled editor font");
				if (rememberLayout)
				{
					try
					{
						auto layout = std::make_unique<Aster::EditorLayout>(Aster::GetExecutablePath().parent_path() /
																			"EditorResources/EditorLayout.json");
						layout->Load();
						m_Appearance = layout->GetAppearance();
						m_Layout = std::move(layout);
					}
					catch (const std::exception& error)
					{
						m_LayoutError = error.what();
					}
				}
				Aster::ApplyEditorAppearance(m_Appearance);
				if (!ImGui_ImplGlfw_InitForVulkan(window, true))
					throw std::runtime_error("Editor platform initialization failed");
			}
			catch (...)
			{
				ImGui::DestroyContext();
				throw;
			}
		}
		~GuiSession()
		{
			try
			{
				SaveLayout(true);
				if (!m_LayoutError.empty())
					std::cerr << "Layout preferences: " << m_LayoutError << '\n';
			}
			catch (...)
			{
			}
			ImGui_ImplGlfw_Shutdown();
			ImGui::DestroyContext();
		}
		GuiSession(const GuiSession&) = delete;
		GuiSession& operator=(const GuiSession&) = delete;
		void SaveLayout(bool force = false)
		{
			if (!m_Layout || (!force && !ImGui::GetIO().WantSaveIniSettings))
				return;
			try
			{
				m_Layout->Save();
			}
			catch (const std::exception& error)
			{
				m_LayoutError = error.what();
				m_Layout.reset(); // Preserve conflicting/invalid preferences until restart.
				ImGui::GetIO().WantSaveIniSettings = false;
			}
		}
		const std::string& GetLayoutError() const
		{
			return m_LayoutError;
		}
		const Aster::EditorAppearance& GetAppearance() const
		{
			return m_Appearance;
		}
		void SetAppearance(const Aster::EditorAppearance& appearance)
		{
			Aster::ValidateEditorAppearance(appearance);
			m_Appearance = appearance;
			if (m_Layout)
				m_Layout->SetAppearance(appearance);
		}

	private:
		// ImGui's dynamic glyph baking borrows these bytes until context shutdown.
		std::vector<unsigned char> m_FontData;
		std::unique_ptr<Aster::EditorLayout> m_Layout;
		std::string m_LayoutError;
		Aster::EditorAppearance m_Appearance;
	};
}

int RunEditor(int argc, char** argv)
{
	Aster::EditorConsole console;
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		console.Open(WantsEditorConsole(arguments));
		bool smoke = false, validation = false;
		bool enableAgent = false;
		bool rememberLayout = true;
		uint16_t agentPort = 0;
		std::string projectPath;
		for (size_t index = 1; index < arguments.size(); ++index)
		{
			std::string_view argument(arguments[index]);
			if (argument == "--smoke")
				smoke = true;
			else if (argument == "--console")
				continue;
			else if (argument == "--no-layout")
				rememberLayout = false;
			else if (argument == "--require-validation")
				validation = true;
			else if (argument == "--project" && index + 1 < arguments.size())
				projectPath = arguments[++index];
			else if (argument == "--agent-port" && index + 1 < arguments.size())
			{
				const std::string_view portText(arguments[++index]);
				unsigned int port = 0;
				const auto parsed = std::from_chars(portText.data(), portText.data() + portText.size(), port);
				if (parsed.ec != std::errc{} || parsed.ptr != portText.data() + portText.size() || port > 65535)
					throw std::invalid_argument("Agent port must be in [0,65535]");
				agentPort = static_cast<uint16_t>(port);
				enableAgent = true;
			}
			else
				throw std::invalid_argument(
					"Usage: AsterEditor [--smoke] [--no-layout] [--console] [--require-validation] "
					"[--project manifest] [--agent-port port]");
		}
		Aster::ProjectDocument project;
		if (!projectPath.empty())
			project.Open(Aster::PathFromUTF8(projectPath));
		Aster::Window window({1280, 800, "Aster Editor"});
		Aster::ApplyEditorApplicationIcon(window.GetNativeHandle());
		Aster::VulkanContext graphics(&window, {validation});
		GuiSession session(window.GetNativeHandle(), rememberLayout && !smoke);
		Aster::GuiRenderer renderer(graphics.GetRHIDevice());
		Aster::SceneViewport sceneViewport(graphics.GetRHIDevice(), renderer);
		Aster::TransformGizmo gizmo;
		Aster::ViewportTools viewportTools;
		Aster::ExportPreview exportPreview;
		Aster::TextWidgets textWidgets;
		Aster::InspectorSections inspectorSections;
		Aster::EditorChrome chrome;
		auto appearance = session.GetAppearance();
		float appliedScale = appearance.Scale;
		Aster::RecentProjects recentProjects(Aster::GetExecutablePath().parent_path() / "AsterEditor.recent.json");
		bool persistRecents = false;
		std::string recentError;
		if (rememberLayout && !smoke)
		{
			try
			{
				recentProjects.Load();
				persistRecents = true;
			}
			catch (const std::exception& error)
			{
				recentError = error.what();
			}
		}
		std::filesystem::path rememberedProject, pendingProject;
		std::optional<std::filesystem::path> requestedProject;
		bool requestCreateProject = false;
		bool requestExportGame = false;
		bool showStartup = !project.IsOpen() && !smoke;
		std::unique_ptr<Aster::ExportJob> exportJob;
		std::string exportConfigurationError;
		try
		{
			exportJob = std::make_unique<Aster::ExportJob>(
				Aster::LoadExportTools(Aster::GetExecutablePath().parent_path() / "EditorResources/ExportTools.json"));
		}
		catch (const std::exception& error)
		{
			exportConfigurationError = error.what();
		}
		std::string renderedSnapshot;
		std::string viewportError;
		std::filesystem::path renderedRoot;
		auto& document = project.GetDocument();
		Aster::InputState playInput;
		Aster::PlaySession play;
		Aster::EditorSceneSnapshot visibleSnapshot;
		bool audiblePlay = false;
		auto startPlay = [&](bool audible)
		{
			play.Start(document, project.IsOpen() ? project.GetRoot() : std::filesystem::current_path(), &playInput,
					   audible ? Aster::AudioOutput::Device : Aster::AudioOutput::Offline);
			audiblePlay = audible;
		};
		std::array<char, 4096> projectInput{};
		std::array<char, 4096> newProjectDirectory{};
		std::array<char, 257> newProjectName{};
		std::memcpy(newProjectName.data(), "My Game", 7);
		bool discardForNewProject = false;
		std::string newProjectError;
		if (projectPath.size() < projectInput.size())
			std::memcpy(projectInput.data(), projectPath.data(), projectPath.size());
		std::string selection;
		bool agentCloseRequested = false;
		auto playAction = [&](std::string_view action)
		{
			if (action == "start")
				startPlay(audiblePlay);
			else if (action == "pause")
				play.SetPaused(true);
			else if (action == "resume")
				play.SetPaused(false);
			else if (action == "step")
				play.Step();
			else if (action == "stop")
				play.Stop();
			const auto state = play.GetState();
			const char* name = state == Aster::PlayState::Stopped	? "stopped"
							   : state == Aster::PlayState::Running ? "running"
							   : state == Aster::PlayState::Paused	? "paused"
																	: "faulted";
			nlohmann::json result = {{"state", name},
									 {"ticks", play.GetTickCount()},
									 {"revision", document.GetRevision().ToString()},
									 {"playRevision", play.GetRevision().ToString()},
									 {"audioOutput", state == Aster::PlayState::Stopped ? "none"
													 : play.GetAudioOutput() == Aster::AudioOutput::Device
														 ? "device"
														 : "offline"}};
			if (action == "get")
				result["scene"] = play.GetScene()
									  ? nlohmann::json::parse(Aster::SceneSerializer::Serialize(*play.GetScene()))
									  : nlohmann::json(nullptr);
			return result.dump();
		};
		Aster::AgentController agentController(
			project, selection,
			{[&]
			 {
				 sceneViewport.SetSceneCamera(false);
				 sceneViewport.Update(document.GetScene(),
									  project.IsOpen() ? project.GetRoot() : std::filesystem::current_path());
				 sceneViewport.FrameAll();
				 renderedSnapshot.clear();
			 },
			 [&]
			 {
				 sceneViewport.ReloadAssets();
				 renderedSnapshot.clear();
			 },
			 [&] { agentCloseRequested = true; }, [&] { return play.GetState() != Aster::PlayState::Stopped; },
			 playAction,
			 [&](std::string_view action)
			 {
				 if (action != "status")
					 sceneViewport.SetSceneCamera(action == "scene");
				 return nlohmann::json{{"mode", sceneViewport.IsSceneCameraRequested() ? "scene" : "editor"},
									   {"active", sceneViewport.IsUsingSceneCamera() ? "scene" : "editor"}}
					 .dump();
			 },
			 [&](uint32_t maxEdge) { return Aster::EncodeViewportImage(sceneViewport.Capture(maxEdge)); },
			 [&](const Aster::InputState& input)
			 {
				 play.Step(input);
				 return playAction("status");
			 },
			 [&](bool audible)
			 {
				 startPlay(audible);
				 return playAction("status");
			 },
			 [&](glm::vec2 orbit, glm::vec2 pan, float zoom)
			 {
				 sceneViewport.Navigate(orbit, pan, zoom);
				 return nlohmann::json{{"mode", sceneViewport.IsSceneCameraRequested() ? "scene" : "editor"},
									   {"active", sceneViewport.IsUsingSceneCamera() ? "scene" : "editor"}}
					 .dump();
			 }},
			exportJob.get());
		std::unique_ptr<Aster::AgentServer> agentServer;
		if (enableAgent)
		{
			agentServer = std::make_unique<Aster::AgentServer>(Aster::AgentServerSettings{agentPort, ReadAgentToken()});
			std::cerr << nlohmann::json{{"format", "aster.agent.endpoint"},
										{"version", 1},
										{"url",
										 "http://127.0.0.1:" + std::to_string(agentServer->GetPort()) + "/v1/command"}}
							 .dump()
					  << std::endl;
		}
		std::string meshDraftEntity, meshDraftSource;
		std::array<char, 4097> meshDraft{};
		uint32_t meshIndexDraft = 0;
		std::string environmentDraftEntity, environmentDraftSource;
		std::array<char, 4097> environmentDraft{};
		float environmentIntensity = 1, environmentRotation = 0;
		std::string lightDraftEntity, lightDraftSource;
		std::array<float, 3> lightColor{1, 1, 1};
		float lightIntensity = 3;
		std::string renderDraftEntity, renderDraftSource;
		Aster::RenderSettingsComponent renderDraft;
		std::string physicsDraftEntity, physicsDraftSource;
		Aster::RigidBodyComponent physicsBodyDraft;
		Aster::ColliderComponent colliderDraft;
		std::array<char, 1024> scriptDraft{};
		std::string scriptDraftEntity, scriptDraftSource;
		std::array<char, 1024> audioDraftPath{};
		Aster::AudioSourceComponent audioDraft;
		std::string audioDraftEntity, audioDraftSource;
		std::string status = "Ready";
		bool resetWorkspace = false;
		Aster::AssetBrowser assetBrowser;
		std::string cameraDraftEntity, cameraDraftSource;
		Aster::CameraComponent cameraDraft;
		unsigned frame = 0;
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
		auto apply = [&](const nlohmann::json& patch)
		{
			try
			{
				document.Apply(nlohmann::json{{"format", "aster.commands"}, {"version", 1}, {"patch", patch}}.dump());
				status = "Scene updated";
			}
			catch (const std::exception& error)
			{
				status = error.what();
			}
		};
		auto addEntity = [&]
		{
			selection = Aster::UUID::Generate().ToString();
			nlohmann::json entity;
			entity["id"] = selection;
			entity["components"]["Tag"] = {{"name", "Entity"}};
			entity["components"]["Transform"] = {
				{"position", {0, 0, 0}}, {"rotation", {1, 0, 0, 0}}, {"scale", {1, 1, 1}}};
			apply(nlohmann::json::array({{{"op", "add"}, {"path", "/entities/-"}, {"value", entity}}}));
		};
		bool running = true;
		auto setProjectPath = [&](const std::filesystem::path& path)
		{
			const auto text = Aster::PathToUTF8(path);
			if (text.size() >= projectInput.size())
				throw std::invalid_argument("Project path exceeds the editor path field capacity");
			projectInput.fill(0);
			std::memcpy(projectInput.data(), text.data(), text.size());
		};
		auto chooseProject = [&]
		{
			try
			{
				if (const auto path =
						Aster::PickProjectFile(window.GetNativeHandle(),
											   project.IsOpen() ? project.GetRoot() : std::filesystem::current_path()))
				{
					setProjectPath(*path);
					requestedProject = *path;
				}
			}
			catch (const std::exception& error)
			{
				status = error.what();
			}
		};
		auto openProject = [&]
		{
			try
			{
				const auto canonical = std::filesystem::canonical(pendingProject);
				if (Aster::PathToUTF8(canonical).size() >= projectInput.size())
					throw std::invalid_argument("Project path exceeds the editor path field capacity");
				project.Open(canonical);
				selection.clear();
				setProjectPath(project.GetProjectFile());
				showStartup = false;
				status = "Project opened";
			}
			catch (const std::exception& error)
			{
				status = error.what();
			}
		};
		Aster::GameplayFocus gameplayFocus;
		glm::dvec2 gameplayImageMinimum{0}, gameplayImageMaximum{0};
		std::optional<Aster::InputViewport> gameplayViewport;
		auto makeChromeState = [&](bool exporting)
		{
			Aster::EditorChromeState result;
			const auto playState = play.GetState();
			result.ProjectName = project.IsOpen() ? project.GetName() : "Untitled";
			result.DeviceName = graphics.GetDeviceName();
			result.Status = status;
			result.Playback = playState == Aster::PlayState::Running   ? "Playing"
							  : playState == Aster::PlayState::Paused  ? "Paused"
							  : playState == Aster::PlayState::Faulted ? "Faulted"
																	   : "Stopped";
			result.Recents = recentProjects.GetProjects();
			result.Entities =
				play.GetScene() ? play.GetScene()->GetEntityCount() : document.GetScene().GetEntityCount();
			result.PlayTicks = play.GetTickCount();
			result.Modified = project.IsModified();
			const bool ready = !document.IsTransactionActive() && !exporting;
			result.CanEdit = ready && playState == Aster::PlayState::Stopped;
			result.CanSave = result.CanEdit && project.IsOpen();
			result.CanUndo = result.CanEdit && document.CanUndo();
			result.CanRedo = result.CanEdit && document.CanRedo();
			result.CanPlay = result.CanEdit;
			result.CanPause = ready && playState == Aster::PlayState::Running;
			result.CanResume = result.CanStep = ready && playState == Aster::PlayState::Paused;
			result.CanStop = ready && playState != Aster::PlayState::Stopped;
			result.GameplayCaptured = gameplayFocus.IsCaptured();
			return result;
		};
		auto previousTime = std::chrono::steady_clock::now();
		while (running)
		{
			window.PollEvents();
			const auto now = std::chrono::steady_clock::now();
			const auto elapsed = std::chrono::duration<double>(now - previousTime).count();
			previousTime = now;
			if (agentServer)
				agentServer->PumpOne([&](std::string_view request) { return agentController.Execute(request); });
			if (project.IsOpen() && project.GetProjectFile() != rememberedProject)
			{
				rememberedProject = project.GetProjectFile();
				showStartup = false;
				try
				{
					recentProjects.Remember(rememberedProject);
					if (persistRecents)
						recentProjects.Save();
				}
				catch (const std::exception& error)
				{
					recentError = error.what();
				}
			}
			const auto& nativeInput = window.GetInput();
			const auto cursor = nativeInput.GetCursorPosition();
			bool clickedOutside = false;
			for (size_t button = 0; button < static_cast<size_t>(Aster::MouseButton::Count); ++button)
				clickedOutside |= nativeInput.WasMousePressed(static_cast<Aster::MouseButton>(button)) &&
								  (cursor.x < gameplayImageMinimum.x || cursor.y < gameplayImageMinimum.y ||
								   cursor.x >= gameplayImageMaximum.x || cursor.y >= gameplayImageMaximum.y);
			gameplayFocus.Update(nativeInput, play.GetState() == Aster::PlayState::Running, clickedOutside);
			const bool exporting = exportJob && exportJob->GetStatus().State == Aster::ExportJobState::Running;
			if (agentCloseRequested)
				break;
			const bool closeRequested = window.ShouldClose();
			if (closeRequested && gizmo.IsActive())
				gizmo.Cancel(document);
			if (closeRequested && !project.IsModified())
				break;
			if (closeRequested)
				window.SetShouldClose(false);
			if (appliedScale != appearance.Scale)
			{
				Aster::ApplyEditorAppearance(appearance);
				appliedScale = appearance.Scale;
			}
			ImGui_ImplGlfw_NewFrame();
			gameplayFocus.ApplyNavigation();
			ImGui::NewFrame();
			const bool pointerOverGame = Aster::GameplayFocus::IsPointerOverViewport("Viewport");
			if (!pointerOverGame)
				for (size_t button = 0; button < static_cast<size_t>(Aster::MouseButton::Count); ++button)
					if (nativeInput.WasMousePressed(static_cast<Aster::MouseButton>(button)))
						gameplayFocus.Release();
			gameplayFocus.Route(playInput, nativeInput);
			if (gameplayViewport)
			{
				auto mapping = *gameplayViewport;
				mapping.PointerEnabled = pointerOverGame;
				playInput.SetViewport(mapping);
			}
			else
				playInput.ClearViewport();
			try
			{
				if (play.GetState() == Aster::PlayState::Running)
				{
					if (play.Advance(elapsed).Steps)
						window.EndInputTick();
				}
			}
			catch (const std::exception& error)
			{
				status = error.what();
			}
			if (!gameplayFocus.IsCaptured() || play.GetState() != Aster::PlayState::Running)
				window.EndInputTick();
			gizmo.BeginFrame(document);
			if (closeRequested)
				ImGui::OpenPopup("Close without saving?");
			if (ImGui::BeginPopupModal("Close without saving?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			{
				ImGui::TextUnformatted("The scene has unsaved changes.");
				if (ImGui::Button("Discard and close"))
				{
					running = false;
					ImGui::CloseCurrentPopup();
				}
				ImGui::SameLine();
				if (ImGui::Button("Cancel"))
					ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
			}
			Aster::EditorRequests requests;
			auto chromeState = makeChromeState(exporting);
			const bool projectWasVisible = appearance.Project;
			chrome.DrawMenus(chromeState, appearance, requests);
			if (requests.ResetWorkspace && !document.IsTransactionActive())
			{
				resetWorkspace = true;
				appearance.Hierarchy = appearance.Inspector = appearance.Viewport = appearance.Assets =
					appearance.Diagnostics = true;
				appearance.Project = false;
			}
			if (requests.Welcome)
				showStartup = true;
			if (requests.Close)
				window.SetShouldClose(true);
			if (requests.NewProject)
				requestCreateProject = true;
			if (requests.Export)
				requestExportGame = true;
			if (requests.Recent)
				requestedProject = std::move(requests.Recent);
			if (requests.OpenProject)
				chooseProject();
			if (requests.Save && chromeState.CanSave)
			{
				try
				{
					project.SaveScene();
					status = "Scene saved";
				}
				catch (const std::exception& error)
				{
					status = error.what();
				}
			}
			if (requests.Undo && chromeState.CanUndo)
				document.Undo();
			if (requests.Redo && chromeState.CanRedo)
				document.Redo();
			if (requests.AddEntity && chromeState.CanEdit)
				addEntity();
			const auto* viewport = ImGui::GetMainViewport();
			const float toolbarHeight = Aster::EditorChrome::GetToolbarHeight();
			const float statusHeight = Aster::EditorChrome::GetStatusHeight();
			Aster::DrawEditorWorkspace(resetWorkspace, toolbarHeight, statusHeight);
			resetWorkspace = false;
			constexpr auto barFlags = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings |
									  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
									  ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar;
			ImGui::SetNextWindowPos(viewport->WorkPos);
			ImGui::SetNextWindowSize({viewport->WorkSize.x, toolbarHeight});
			ImGui::Begin("##AsterToolbar", nullptr, barFlags | ImGuiWindowFlags_HorizontalScrollbar);
			chrome.DrawToolbar(chromeState, requests);
			ImGui::SameLine();
			ImGui::BeginDisabled(!chromeState.CanEdit);
			ImGui::Checkbox("Audible play", &audiblePlay);
			ImGui::EndDisabled();
			ImGui::End();
			if (!requests.Playback.empty())
			{
				try
				{
					playAction(requests.Playback);
				}
				catch (const std::exception& error)
				{
					status = error.what();
				}
			}
			if (requestedProject || requestCreateProject || requestExportGame)
				appearance.Project = true;
			if (appearance.Project)
			{
				if (!projectWasVisible || requestedProject || requestCreateProject || requestExportGame ||
					requests.ProjectTools)
				{
					ImGui::SetNextWindowCollapsed(false);
					ImGui::SetNextWindowFocus();
				}
				ImGui::SetNextWindowSize({900, 240}, ImGuiCond_FirstUseEver);
				if (ImGui::Begin("Project", &appearance.Project, ImGuiWindowFlags_HorizontalScrollbar))
				{
					const bool modalHostReady = Aster::EditorChrome::IsModalHostReady();
					ImGui::BeginDisabled(document.IsTransactionActive() ||
										 play.GetState() != Aster::PlayState::Stopped || exporting);
					ImGui::TextUnformatted("Aster scene document");
					ImGui::Text("Project: %s%s", project.IsOpen() ? project.GetName().c_str() : "Untitled",
								project.IsModified() ? " *" : "");
					ImGui::SetNextItemWidth(400);
					textWidgets.InputText("Project file", projectInput.data(), projectInput.size());
					ImGui::SameLine();
					if (ImGui::Button("Open"))
					{
						try
						{
							requestedProject = Aster::PathFromUTF8(projectInput.data());
						}
						catch (const std::exception& error)
						{
							status = error.what();
						}
					}
					ImGui::SameLine();
					if (ImGui::Button("Browse..."))
						chooseProject();
					if (requestedProject && modalHostReady)
					{
						pendingProject = std::move(*requestedProject);
						requestedProject.reset();
						if (document.IsTransactionActive() || play.GetState() != Aster::PlayState::Stopped || exporting)
							status = "Stop playback and finish active edits or exports before opening a project";
						else if (project.IsModified())
							ImGui::OpenPopup("Discard unsaved changes?");
						else
							openProject();
					}
					if (ImGui::BeginPopupModal("Discard unsaved changes?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
					{
						ImGui::TextUnformatted("Opening another project will discard unsaved scene changes.");
						if (ImGui::Button("Discard and open"))
						{
							openProject();
							ImGui::CloseCurrentPopup();
						}
						ImGui::SameLine();
						if (ImGui::Button("Cancel"))
							ImGui::CloseCurrentPopup();
						ImGui::EndPopup();
					}
					ImGui::SameLine();
					if (ImGui::Button("New project"))
						requestCreateProject = true;
					ImGui::SameLine();
					if (ImGui::Button("Recent projects"))
						ImGui::OpenPopup("Recent projects");
					if (ImGui::BeginPopup("Recent projects"))
					{
						if (recentProjects.GetProjects().empty())
							ImGui::TextDisabled("No recent projects");
						int recentIndex = 0;
						for (const auto& path : recentProjects.GetProjects())
						{
							ImGui::PushID(recentIndex++);
							if (ImGui::MenuItem(Aster::PathToUTF8(path).c_str()))
								requestedProject = path;
							ImGui::PopID();
						}
						ImGui::EndPopup();
					}
					if (requestCreateProject && modalHostReady)
					{
						requestCreateProject = false;
						discardForNewProject = false;
						newProjectError.clear();
						if (!document.IsTransactionActive() && play.GetState() == Aster::PlayState::Stopped &&
							!exporting)
							ImGui::OpenPopup("Create project");
					}
					if (ImGui::BeginPopupModal("Create project", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
					{
						ImGui::TextUnformatted("Creates a new directory. Its parent must already exist.");
						ImGui::SetNextItemWidth(400);
						textWidgets.InputText("Directory", newProjectDirectory.data(), newProjectDirectory.size());
						ImGui::SameLine();
						if (ImGui::Button("Choose parent..."))
						{
							try
							{
								if (const auto parent = Aster::PickProjectDirectory(
										window.GetNativeHandle(), project.IsOpen() ? project.GetRoot().parent_path()
																				   : std::filesystem::current_path()))
								{
									auto child = Aster::PathFromUTF8(newProjectName.data());
									if (child.empty() || child.has_parent_path() || child.has_root_path() ||
										child == "." || child == "..")
										child = "New Project";
									const auto path = Aster::PathToUTF8(*parent / child);
									if (path.size() >= newProjectDirectory.size())
										throw std::invalid_argument(
											"New project directory exceeds the editor path field capacity");
									newProjectDirectory.fill(0);
									std::memcpy(newProjectDirectory.data(), path.data(), path.size());
								}
							}
							catch (const std::exception& error)
							{
								newProjectError = error.what();
							}
						}
						textWidgets.InputText("Name", newProjectName.data(), newProjectName.size());
						if (project.IsModified())
							ImGui::Checkbox("Discard unsaved scene changes", &discardForNewProject);
						ImGui::BeginDisabled(!newProjectDirectory[0] || !newProjectName[0] ||
											 (project.IsModified() && !discardForNewProject));
						if (ImGui::Button("Create"))
						{
							try
							{
								project.Create(Aster::PathFromUTF8(newProjectDirectory.data()), newProjectName.data(),
											   discardForNewProject);
								selection.clear();
								const auto path = Aster::PathToUTF8(project.GetProjectFile());
								projectInput.fill(0);
								if (path.size() < projectInput.size())
									std::memcpy(projectInput.data(), path.data(), path.size());
								status = "Project created";
								showStartup = false;
								ImGui::CloseCurrentPopup();
							}
							catch (const std::exception& error)
							{
								newProjectError = error.what();
							}
						}
						ImGui::EndDisabled();
						ImGui::SameLine();
						if (ImGui::Button("Cancel"))
							ImGui::CloseCurrentPopup();
						if (!newProjectError.empty())
							ImGui::TextWrapped("%s", newProjectError.c_str());
						ImGui::EndPopup();
					}
					ImGui::SameLine();
					ImGui::BeginDisabled(!project.IsOpen());
					if (ImGui::Button("Save scene"))
					{
						try
						{
							project.SaveScene();
							status = "Scene saved";
						}
						catch (const std::exception& error)
						{
							status = error.what();
						}
					}
					ImGui::EndDisabled();
					ImGui::SameLine();
					ImGui::EndDisabled();
					exportPreview.Draw(project, exportJob.get(),
									   document.IsTransactionActive() || play.GetState() != Aster::PlayState::Stopped,
									   exportConfigurationError, requestExportGame && modalHostReady);
					if (modalHostReady)
						requestExportGame = false;
				}
				ImGui::End();
			}
			if (auto prefab = assetBrowser.Draw(project, appearance.Assets,
												!document.IsTransactionActive() &&
													play.GetState() == Aster::PlayState::Stopped && !exporting))
			{
				try
				{
					const auto created = project.InstantiatePrefab(*prefab);
					if (!created.empty())
						selection = created.front().ToString();
					status = "Instantiated " + std::to_string(created.size()) + " prefab entities";
				}
				catch (const std::exception& error)
				{
					status = error.what();
				}
			}
			const auto& display = visibleSnapshot.Refresh(document, play);
			const auto& snapshot = display.Document;
			if (appearance.Hierarchy)
			{
				ImGui::SetNextWindowSize({260, 420}, ImGuiCond_FirstUseEver);
				if (ImGui::Begin("Hierarchy", &appearance.Hierarchy))
				{
					ImGui::BeginDisabled(document.IsTransactionActive());
					Aster::DrawHierarchy(display, selection);
					ImGui::EndDisabled();
				}
				ImGui::End();
			}
			if (appearance.Inspector)
			{
				ImGui::SetNextWindowSize({340, 500}, ImGuiCond_FirstUseEver);
				if (ImGui::Begin("Inspector", &appearance.Inspector))
				{
					bool inspected = false;
					ImGui::BeginDisabled(document.IsTransactionActive() ||
										 play.GetState() != Aster::PlayState::Stopped || exporting);
					for (size_t index = 0; index < snapshot["entities"].size(); ++index)
					{
						const auto& entity = snapshot["entities"][index];
						if (entity["id"] != selection)
							continue;
						inspected = true;
						ImGui::PushID(selection.c_str());
						ImGui::TextDisabled("Entity %s", selection.c_str());
						ImGui::PushItemWidth(-150.0f * appearance.Scale);
						textWidgets.SetResponsiveLabels(true);
						const auto prefix = "/entities/" + std::to_string(index);
						const auto& components = entity["components"];
						inspectorSections.DrawAddMenu(selection, components);
						if (inspectorSections.Begin("Tag", "Tag", components.contains("Tag")))
						{
							std::array<char, 1024> name{};
							const auto value =
								components.contains("Tag") ? components["Tag"]["name"].get<std::string>() : "Entity";
							if (value.size() < name.size())
							{
								std::memcpy(name.data(), value.data(), value.size());
								const bool entered =
									textWidgets.InputText("Name (Enter to apply)", name.data(), name.size(),
														  ImGuiInputTextFlags_EnterReturnsTrue);
								if (entered || (!components.contains("Tag") && ImGui::Button("Add tag")))
									apply(nlohmann::json::array({{{"op", "add"},
																  {"path", prefix + "/components/Tag"},
																  {"value", {{"name", name.data()}}}}}));
							}
							else
								ImGui::TextUnformatted("Name exceeds inline editor capacity");
							if (components.contains("Tag") && ImGui::Button("Remove tag"))
								apply(
									nlohmann::json::array({{{"op", "remove"}, {"path", prefix + "/components/Tag"}}}));
						}
						if (components.contains("Transform") && inspectorSections.Begin("Transform", "Transform", true))
						{
							for (const char* field : {"position", "scale"})
							{
								auto value = components["Transform"][field].get<std::array<float, 3>>();
								if (textWidgets.InputFloat3(std::string_view(field) == "position" ? "Position (XYZ)"
																								  : "Scale (XYZ)",
															value.data(), "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
									apply(nlohmann::json::array({{{"op", "replace"},
																  {"path", prefix + "/components/Transform/" + field},
																  {"value", value}}}));
							}
							auto rotation = components["Transform"]["rotation"].get<std::array<float, 4>>();
							if (textWidgets.InputFloat4("Rotation (WXYZ)", rotation.data(), "%.3f",
														ImGuiInputTextFlags_EnterReturnsTrue))
								apply(nlohmann::json::array({{{"op", "replace"},
															  {"path", prefix + "/components/Transform/rotation"},
															  {"value", rotation}}}));
							if (ImGui::Button("Remove transform"))
								apply(nlohmann::json::array(
									{{{"op", "remove"}, {"path", prefix + "/components/Transform"}}}));
						}
						else if (!components.contains("Transform") &&
								 inspectorSections.Begin("Transform", "Transform", false) &&
								 ImGui::Button("Add identity transform"))
						{
							const nlohmann::json identity = {
								{"position", {0, 0, 0}}, {"rotation", {1, 0, 0, 0}}, {"scale", {1, 1, 1}}};
							apply(nlohmann::json::array(
								{{{"op", "add"}, {"path", prefix + "/components/Transform"}, {"value", identity}}}));
						}
						const auto cameraSource = components.contains("Camera") ? components["Camera"].dump() : "";
						if (cameraDraftEntity != selection || cameraDraftSource != cameraSource)
						{
							cameraDraft = {};
							if (components.contains("Camera"))
							{
								cameraDraft.VerticalFovRadians = components["Camera"]["verticalFov"].get<float>();
								cameraDraft.NearClip = components["Camera"]["near"].get<float>();
								cameraDraft.FarClip = components["Camera"]["far"].get<float>();
							}
							cameraDraftEntity = selection;
							cameraDraftSource = cameraSource;
						}
						if (inspectorSections.Begin("Camera", "Camera", components.contains("Camera")))
						{
							textWidgets.InputFloat("Vertical FOV (radians)", &cameraDraft.VerticalFovRadians);
							textWidgets.InputFloat("Near clip", &cameraDraft.NearClip);
							textWidgets.InputFloat("Far clip", &cameraDraft.FarClip);
							if (ImGui::Button("Set camera"))
								apply(nlohmann::json::array({{{"op", "add"},
															  {"path", prefix + "/components/Camera"},
															  {"value",
															   {{"verticalFov", cameraDraft.VerticalFovRadians},
																{"near", cameraDraft.NearClip},
																{"far", cameraDraft.FarClip}}}}}));
							if (components.contains("Camera") && ImGui::Button("Remove camera"))
								apply(nlohmann::json::array(
									{{{"op", "remove"}, {"path", prefix + "/components/Camera"}}}));
						}
						const auto source =
							components.contains("MeshRenderer") ? components["MeshRenderer"].dump() : "";
						if (meshDraftEntity != selection || meshDraftSource != source)
						{
							meshDraft.fill(0);
							meshIndexDraft = 0;
							if (components.contains("MeshRenderer"))
							{
								const auto asset = components["MeshRenderer"]["asset"].get<std::string>();
								std::memcpy(meshDraft.data(), asset.data(), asset.size());
								meshIndexDraft = components["MeshRenderer"]["mesh"].get<uint32_t>();
							}
							meshDraftEntity = selection;
							meshDraftSource = source;
						}
						if (inspectorSections.Begin("MeshRenderer", "Mesh renderer",
													components.contains("MeshRenderer")))
						{
							textWidgets.InputText("Asset path", meshDraft.data(), meshDraft.size());
							textWidgets.InputUnsigned("Mesh index", &meshIndexDraft);
							if (ImGui::Button("Set mesh"))
								apply(nlohmann::json::array(
									{{{"op", "add"},
									  {"path", prefix + "/components/MeshRenderer"},
									  {"value", {{"asset", meshDraft.data()}, {"mesh", meshIndexDraft}}}}}));
							if (components.contains("MeshRenderer") && ImGui::Button("Remove mesh"))
								apply(nlohmann::json::array(
									{{{"op", "remove"}, {"path", prefix + "/components/MeshRenderer"}}}));
						}
						const auto environmentSource =
							components.contains("Environment") ? components["Environment"].dump() : "";
						if (environmentDraftEntity != selection || environmentDraftSource != environmentSource)
						{
							environmentDraft.fill(0);
							environmentIntensity = 1;
							environmentRotation = 0;
							if (components.contains("Environment"))
							{
								const auto& environment = components["Environment"];
								auto asset = environment["asset"].get<std::string>();
								std::memcpy(environmentDraft.data(), asset.data(), asset.size());
								environmentIntensity = environment["intensity"].get<float>();
								environmentRotation = environment["rotation"].get<float>();
							}
							environmentDraftEntity = selection;
							environmentDraftSource = environmentSource;
						}
						if (inspectorSections.Begin("Environment", "Environment lighting",
													components.contains("Environment")))
						{
							textWidgets.InputText("HDR asset", environmentDraft.data(), environmentDraft.size());
							textWidgets.InputFloat("Intensity", &environmentIntensity);
							textWidgets.InputFloat("Rotation (radians)", &environmentRotation);
							if (ImGui::Button("Set environment"))
								apply(nlohmann::json::array({{{"op", "add"},
															  {"path", prefix + "/components/Environment"},
															  {"value",
															   {{"asset", environmentDraft.data()},
																{"intensity", environmentIntensity},
																{"rotation", environmentRotation}}}}}));
							if (components.contains("Environment") && ImGui::Button("Remove environment"))
								apply(nlohmann::json::array(
									{{{"op", "remove"}, {"path", prefix + "/components/Environment"}}}));
						}
						const auto lightSource =
							components.contains("DirectionalLight") ? components["DirectionalLight"].dump() : "";
						if (lightDraftEntity != selection || lightDraftSource != lightSource)
						{
							lightColor = {1, 1, 1};
							lightIntensity = 3;
							if (components.contains("DirectionalLight"))
							{
								lightColor = components["DirectionalLight"]["color"].get<std::array<float, 3>>();
								lightIntensity = components["DirectionalLight"]["intensity"].get<float>();
							}
							lightDraftEntity = selection;
							lightDraftSource = lightSource;
						}
						if (inspectorSections.Begin("DirectionalLight", "Directional light",
													components.contains("DirectionalLight")))
						{
							textWidgets.InputFloat3("Light color (linear)", lightColor.data());
							textWidgets.InputFloat("Light intensity", &lightIntensity);
							ImGui::TextUnformatted("Entity rotation aims local -Z along light travel.");
							if (ImGui::Button("Set directional light"))
								apply(nlohmann::json::array(
									{{{"op", "add"},
									  {"path", prefix + "/components/DirectionalLight"},
									  {"value", {{"color", lightColor}, {"intensity", lightIntensity}}}}}));
							if (components.contains("DirectionalLight") && ImGui::Button("Remove directional light"))
								apply(nlohmann::json::array(
									{{{"op", "remove"}, {"path", prefix + "/components/DirectionalLight"}}}));
						}
						const auto renderSource =
							components.contains("RenderSettings") ? components["RenderSettings"].dump() : "";
						if (renderDraftEntity != selection || renderDraftSource != renderSource)
						{
							renderDraft = {};
							if (components.contains("RenderSettings"))
							{
								const auto& settings = components["RenderSettings"];
								const auto& ambient = settings["ambientOcclusion"];
								renderDraft.ExposureEV = settings["exposure"].get<float>();
								renderDraft.ShadowsEnabled = settings["shadows"].get<bool>();
								renderDraft.AmbientOcclusionEnabled = ambient["enabled"].get<bool>();
								renderDraft.AmbientRadius = ambient["radius"].get<float>();
								renderDraft.AmbientBias = ambient["bias"].get<float>();
								renderDraft.AmbientStrength = ambient["strength"].get<float>();
							}
							renderDraftEntity = selection;
							renderDraftSource = renderSource;
						}
						if (inspectorSections.Begin("RenderSettings", "Scene rendering",
													components.contains("RenderSettings")))
						{
							textWidgets.InputFloat("Exposure (stops)", &renderDraft.ExposureEV);
							ImGui::Checkbox("Shadows", &renderDraft.ShadowsEnabled);
							ImGui::Checkbox("Ambient occlusion", &renderDraft.AmbientOcclusionEnabled);
							textWidgets.InputFloat("AO radius", &renderDraft.AmbientRadius);
							textWidgets.InputFloat("AO bias", &renderDraft.AmbientBias);
							textWidgets.InputFloat("AO strength", &renderDraft.AmbientStrength);
							if (ImGui::Button("Set render settings"))
								apply(nlohmann::json::array({{{"op", "add"},
															  {"path", prefix + "/components/RenderSettings"},
															  {"value",
															   {{"exposure", renderDraft.ExposureEV},
																{"shadows", renderDraft.ShadowsEnabled},
																{"ambientOcclusion",
																 {{"enabled", renderDraft.AmbientOcclusionEnabled},
																  {"radius", renderDraft.AmbientRadius},
																  {"bias", renderDraft.AmbientBias},
																  {"strength", renderDraft.AmbientStrength}}}}}}}));
							if (components.contains("RenderSettings") && ImGui::Button("Remove render settings"))
								apply(nlohmann::json::array(
									{{{"op", "remove"}, {"path", prefix + "/components/RenderSettings"}}}));
						}
						const auto physicsSource = components.contains("RigidBody")
													   ? components["RigidBody"].dump() + components["Collider"].dump()
													   : "";
						if (physicsDraftEntity != selection || physicsDraftSource != physicsSource)
						{
							physicsBodyDraft = {};
							colliderDraft = {};
							if (components.contains("RigidBody"))
							{
								const auto& body = components["RigidBody"];
								auto motion = body["motion"].get<std::string>();
								physicsBodyDraft.Motion = motion == "static"	  ? Aster::BodyMotion::Static
														  : motion == "kinematic" ? Aster::BodyMotion::Kinematic
																				  : Aster::BodyMotion::Dynamic;
								physicsBodyDraft.Mass = body["mass"].get<float>();
								physicsBodyDraft.Friction = body["friction"].get<float>();
								physicsBodyDraft.Restitution = body["restitution"].get<float>();
								physicsBodyDraft.GravityScale = body["gravityScale"].get<float>();
								physicsBodyDraft.Sensor = body["sensor"].get<bool>();
								physicsBodyDraft.Continuous = body["continuous"].get<bool>();
								const auto velocity = body["linearVelocity"].get<std::array<float, 3>>();
								physicsBodyDraft.InitialLinearVelocity = {velocity[0], velocity[1], velocity[2]};
								const auto& collider = components["Collider"];
								auto shape = collider["shape"].get<std::string>();
								colliderDraft.Shape = shape == "box"	  ? Aster::ColliderShape::Box
													  : shape == "sphere" ? Aster::ColliderShape::Sphere
																		  : Aster::ColliderShape::Capsule;
								if (colliderDraft.Shape == Aster::ColliderShape::Box)
								{
									auto extents = collider["halfExtents"].get<std::array<float, 3>>();
									colliderDraft.HalfExtents = {extents[0], extents[1], extents[2]};
								}
								else
									colliderDraft.Radius = collider["radius"].get<float>();
								if (colliderDraft.Shape == Aster::ColliderShape::Capsule)
									colliderDraft.HalfHeight = collider["halfHeight"].get<float>();
							}
							physicsDraftEntity = selection;
							physicsDraftSource = physicsSource;
						}
						if (inspectorSections.Begin("RigidBody", "Physics", components.contains("RigidBody")))
						{
							int motion = static_cast<int>(physicsBodyDraft.Motion),
								shape = static_cast<int>(colliderDraft.Shape);
							if (ImGui::Combo("Motion", &motion, "Static\0Kinematic\0Dynamic\0"))
								physicsBodyDraft.Motion = static_cast<Aster::BodyMotion>(motion);
							if (ImGui::Combo("Collider", &shape, "Box\0Sphere\0Capsule\0"))
								colliderDraft.Shape = static_cast<Aster::ColliderShape>(shape);
							if (colliderDraft.Shape == Aster::ColliderShape::Box)
								textWidgets.InputFloat3("Half extents", &colliderDraft.HalfExtents.x);
							else
								textWidgets.InputFloat("Radius", &colliderDraft.Radius);
							if (colliderDraft.Shape == Aster::ColliderShape::Capsule)
								textWidgets.InputFloat("Cylinder half height", &colliderDraft.HalfHeight);
							textWidgets.InputFloat("Mass (kg)", &physicsBodyDraft.Mass);
							textWidgets.InputFloat("Friction", &physicsBodyDraft.Friction);
							textWidgets.InputFloat("Restitution", &physicsBodyDraft.Restitution);
							textWidgets.InputFloat("Gravity scale", &physicsBodyDraft.GravityScale);
							textWidgets.InputFloat3("Initial velocity", &physicsBodyDraft.InitialLinearVelocity.x);
							ImGui::Checkbox("Sensor", &physicsBodyDraft.Sensor);
							ImGui::Checkbox("Continuous collision", &physicsBodyDraft.Continuous);
							if (ImGui::Button("Set physics"))
							{
								const char* motions[]{"static", "kinematic", "dynamic"};
								nlohmann::json collider;
								if (colliderDraft.Shape == Aster::ColliderShape::Box)
									collider = {{"shape", "box"},
												{"halfExtents",
												 {colliderDraft.HalfExtents.x, colliderDraft.HalfExtents.y,
												  colliderDraft.HalfExtents.z}}};
								else if (colliderDraft.Shape == Aster::ColliderShape::Sphere)
									collider = {{"shape", "sphere"}, {"radius", colliderDraft.Radius}};
								else
									collider = {{"shape", "capsule"},
												{"radius", colliderDraft.Radius},
												{"halfHeight", colliderDraft.HalfHeight}};
								auto patch = nlohmann::json::array(
									{{{"op", "add"},
									  {"path", prefix + "/components/RigidBody"},
									  {"value",
									   {{"motion", motions[static_cast<int>(physicsBodyDraft.Motion)]},
										{"mass", physicsBodyDraft.Mass},
										{"friction", physicsBodyDraft.Friction},
										{"restitution", physicsBodyDraft.Restitution},
										{"gravityScale", physicsBodyDraft.GravityScale},
										{"sensor", physicsBodyDraft.Sensor},
										{"continuous", physicsBodyDraft.Continuous},
										{"linearVelocity",
										 {physicsBodyDraft.InitialLinearVelocity.x,
										  physicsBodyDraft.InitialLinearVelocity.y,
										  physicsBodyDraft.InitialLinearVelocity.z}}}}},
									 {{"op", "add"}, {"path", prefix + "/components/Collider"}, {"value", collider}}});
								if (!components.contains("Transform"))
									patch.push_back({{"op", "add"},
													 {"path", prefix + "/components/Transform"},
													 {"value",
													  {{"position", {0, 0, 0}},
													   {"rotation", {1, 0, 0, 0}},
													   {"scale", {1, 1, 1}}}}});
								apply(patch);
							}
							if (components.contains("RigidBody") && ImGui::Button("Remove physics"))
								apply(nlohmann::json::array(
									{{{"op", "remove"}, {"path", prefix + "/components/RigidBody"}},
									 {{"op", "remove"}, {"path", prefix + "/components/Collider"}}}));
						}
						const auto scriptSource =
							components.contains("Script") ? components["Script"]["asset"].get<std::string>() : "";
						if (scriptDraftEntity != selection || scriptDraftSource != scriptSource)
						{
							scriptDraft.fill(0);
							if (scriptSource.size() < scriptDraft.size())
								std::memcpy(scriptDraft.data(), scriptSource.data(), scriptSource.size());
							scriptDraftEntity = selection;
							scriptDraftSource = scriptSource;
						}
						if (inspectorSections.Begin("Script", "Lua script", components.contains("Script")))
						{
							textWidgets.InputText("Script asset", scriptDraft.data(), scriptDraft.size());
							if (ImGui::Button("Set script"))
								apply(nlohmann::json::array({{{"op", "add"},
															  {"path", prefix + "/components/Script"},
															  {"value", {{"asset", scriptDraft.data()}}}}}));
							if (components.contains("Script") && ImGui::Button("Remove script"))
								apply(nlohmann::json::array(
									{{{"op", "remove"}, {"path", prefix + "/components/Script"}}}));
						}
						const auto audioSource =
							components.contains("AudioSource") ? components["AudioSource"].dump() : "";
						if (audioDraftEntity != selection || audioDraftSource != audioSource)
						{
							audioDraft = {};
							audioDraftPath.fill(0);
							if (components.contains("AudioSource"))
							{
								const auto& audioComponent = components["AudioSource"];
								auto asset = audioComponent["asset"].get<std::string>();
								if (asset.size() < audioDraftPath.size())
									std::memcpy(audioDraftPath.data(), asset.data(), asset.size());
								audioDraft.Volume = audioComponent["volume"].get<float>();
								audioDraft.Loop = audioComponent["loop"].get<bool>();
								audioDraft.Spatial = audioComponent["spatial"].get<bool>();
								audioDraft.AutoPlay = audioComponent["autoPlay"].get<bool>();
							}
							audioDraftEntity = selection;
							audioDraftSource = audioSource;
						}
						if (inspectorSections.Begin("AudioSource", "Audio source", components.contains("AudioSource")))
						{
							textWidgets.InputText("Audio asset", audioDraftPath.data(), audioDraftPath.size());
							textWidgets.InputFloat("Volume", &audioDraft.Volume);
							ImGui::Checkbox("Loop", &audioDraft.Loop);
							ImGui::Checkbox("Spatial", &audioDraft.Spatial);
							ImGui::Checkbox("Auto play", &audioDraft.AutoPlay);
							if (ImGui::Button("Set audio"))
								apply(nlohmann::json::array({{{"op", "add"},
															  {"path", prefix + "/components/AudioSource"},
															  {"value",
															   {{"asset", audioDraftPath.data()},
																{"volume", audioDraft.Volume},
																{"loop", audioDraft.Loop},
																{"spatial", audioDraft.Spatial},
																{"autoPlay", audioDraft.AutoPlay}}}}}));
							if (components.contains("AudioSource") && ImGui::Button("Remove audio"))
								apply(nlohmann::json::array(
									{{{"op", "remove"}, {"path", prefix + "/components/AudioSource"}}}));
						}
						ImGui::Spacing();
						ImGui::Separator();
						if (ImGui::Button("Duplicate entity"))
						{
							try
							{
								selection = document.DuplicateEntity(Aster::UUID::Parse(selection)).ToString();
								status = "Entity duplicated";
							}
							catch (const std::exception& error)
							{
								status = error.what();
							}
						}
						const float actionRight = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
						if (ImGui::GetItemRectMax().x + ImGui::CalcTextSize("Delete entity").x +
								ImGui::GetStyle().FramePadding.x * 2 + ImGui::GetStyle().ItemSpacing.x <=
							actionRight)
							ImGui::SameLine();
						if (ImGui::Button("Delete entity"))
						{
							apply(nlohmann::json::array({{{"op", "remove"}, {"path", prefix}}}));
							selection.clear();
						}
						ImGui::PopItemWidth();
						textWidgets.SetResponsiveLabels(false);
						ImGui::PopID();
						break;
					}
					if (!inspected)
						ImGui::TextWrapped("Select an entity in the Hierarchy or viewport to inspect its components.");
					ImGui::EndDisabled();
				}
				ImGui::End();
			}
			if (appearance.Viewport)
			{
				ImGui::SetNextWindowSize({640, 480}, ImGuiCond_FirstUseEver);
				if (!ImGui::Begin("Viewport", &appearance.Viewport,
								  gameplayFocus.IsCaptured() ? ImGuiWindowFlags_NoNavInputs : 0))
				{
					gameplayFocus.Release();
				}
				else
				{
					sceneViewport.SetPlayback(play.GetScene() != nullptr);
					const auto& visibleScene = play.GetScene() ? *play.GetScene() : document.GetScene();
					const auto& currentSnapshot = visibleSnapshot.Refresh(document, play).Text;
					const auto currentRoot = project.IsOpen() ? project.GetRoot() : std::filesystem::current_path();
					const auto viewportRequests =
						viewportTools.Draw(gizmo.GetOperation(), sceneViewport.IsSceneCameraRequested(),
										   play.GetState() == Aster::PlayState::Stopped && !exporting, gizmo.IsActive(),
										   gameplayFocus.IsCaptured());
					if (viewportRequests.Operation)
						gizmo.SetOperation(*viewportRequests.Operation);
					if (viewportRequests.SceneCamera)
						sceneViewport.SetSceneCamera(*viewportRequests.SceneCamera);
					if (viewportRequests.EditorOrientation)
						sceneViewport.SetEditorOrientation(viewportRequests.EditorOrientation->x,
														   viewportRequests.EditorOrientation->y);
					if (viewportRequests.Reload)
					{
						sceneViewport.ReloadAssets();
						renderedSnapshot.clear();
					}

					if (currentSnapshot != renderedSnapshot || currentRoot != renderedRoot)
					{
						try
						{
							sceneViewport.Update(visibleScene, currentRoot);
							viewportError.clear();
						}
						catch (const std::exception& error)
						{
							sceneViewport.ClearScene();
							status = error.what();
							viewportError = error.what();
						}
						renderedSnapshot = currentSnapshot;
						renderedRoot = currentRoot;
					}
					if (viewportRequests.FrameAll)
					{
						try
						{
							sceneViewport.SetSceneCamera(false);
							sceneViewport.FrameAll();
						}
						catch (const std::exception& error)
						{
							status = error.what();
						}
					}

					ImGui::TextUnformatted(sceneViewport.IsUsingSceneCamera() ? "Scene camera preview"
										   : sceneViewport.IsSceneCameraRequested()
											   ? "No scene camera; editor view"
											   : "Editor view | Right: orbit | Middle: pan | Wheel: zoom");
					if (play.GetState() == Aster::PlayState::Running)
						ImGui::TextColored({0.4f, 0.7f, 1.0f, 1.0f},
										   gameplayFocus.IsCaptured()
											   ? "Gameplay input captured | Esc or click outside to release"
											   : "Click the game to capture keyboard and mouse input");
					const auto available = ImGui::GetContentRegionAvail();
					if (available.x >= 1 && available.y >= 1)
					{
						const auto scale = ImGui::GetIO().DisplayFramebufferScale;
						sceneViewport.Resize(static_cast<uint32_t>(std::clamp(available.x * scale.x, 1.0f, 4096.0f)),
											 static_cast<uint32_t>(std::clamp(available.y * scale.y, 1.0f, 4096.0f)));
						ImGui::Image(sceneViewport.GetImage(), available);
						const bool imageHovered = ImGui::IsItemHovered();
						const auto imageStart = ImGui::GetItemRectMin();
						const auto imageEnd = ImGui::GetItemRectMax();
						try
						{
							(void)Aster::DrawViewportGuides(
								sceneViewport.GetView(), sceneViewport.GetProjection(), sceneViewport.GetEditorFocus(),
								sceneViewport.GetEditorDistance(), {imageStart.x, imageStart.y},
								{available.x, available.y}, viewportTools.GetGuides(),
								play.GetState() == Aster::PlayState::Stopped && !sceneViewport.IsUsingSceneCamera());
						}
						catch (const std::exception& error)
						{
							status = error.what();
						}

						const auto viewportOrigin = ImGui::GetMainViewport()->Pos;
						gameplayImageMinimum = {imageStart.x - viewportOrigin.x, imageStart.y - viewportOrigin.y};
						gameplayImageMaximum = {imageEnd.x - viewportOrigin.x, imageEnd.y - viewportOrigin.y};
						gameplayViewport =
							Aster::InputViewport{gameplayImageMinimum, gameplayImageMaximum - gameplayImageMinimum,
												 sceneViewport.GetViewProjection()};
						if (!gameplayFocus.IsCaptured() && imageHovered &&
							ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
							gameplayFocus.Capture(window.GetInput(), play.GetState() == Aster::PlayState::Running))
						{
							ImGui::SetWindowFocus();
							ImGui::SetNavCursorVisible(false);
							window.EndInputTick(); // The activation click is not a gameplay action.
						}
						if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
							gameplayFocus.Release();
						try
						{
							if (play.GetState() == Aster::PlayState::Stopped && !exporting)
								gizmo.Draw(document, selection, sceneViewport, ImGui::GetItemRectMin(), available);
						}
						catch (const std::exception& error)
						{
							gizmo.Cancel(document);
							status = error.what();
						}
						if (play.GetState() != Aster::PlayState::Running && imageHovered &&
							ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !gizmo.IsActive() && !gizmo.IsHovered())
						{
							const auto mouse = ImGui::GetMousePos();
							try
							{
								const auto picked = sceneViewport.Pick(
									{(mouse.x - imageStart.x) / available.x, (mouse.y - imageStart.y) / available.y});
								selection = picked ? picked->ToString() : "";
							}
							catch (const std::exception& error)
							{
								status = error.what();
							}
						}
						if (play.GetState() == Aster::PlayState::Stopped && imageHovered && !gizmo.IsActive() &&
							!gameplayFocus.IsCaptured())
						{
							const auto& io = ImGui::GetIO();
							const glm::vec2 delta{io.MouseDelta.x, io.MouseDelta.y};
							try
							{
								sceneViewport.Navigate(
									ImGui::IsMouseDown(ImGuiMouseButton_Right) ? delta : glm::vec2(0),
									ImGui::IsMouseDown(ImGuiMouseButton_Middle) ? delta : glm::vec2(0), io.MouseWheel);
							}
							catch (const std::exception& error)
							{
								status = error.what();
							}
						}
					}
					else
						gameplayFocus.Release();
				}
				ImGui::End();
			}
			if (!appearance.Viewport)
			{
				gameplayFocus.Release();
				gameplayImageMinimum = gameplayImageMaximum = glm::dvec2(0);
				gameplayViewport.reset();
			}
			if (appearance.Diagnostics)
			{
				ImGui::SetNextWindowSize({600, 180}, ImGuiCond_FirstUseEver);
				ImGui::Begin("Diagnostics", &appearance.Diagnostics);
				ImGui::TextUnformatted(graphics.GetDeviceName().c_str());
				if (agentServer)
					ImGui::Text("Local agent port: %u", static_cast<unsigned int>(agentServer->GetPort()));
				ImGui::TextWrapped("%s", status.c_str());
				if (!session.GetLayoutError().empty())
					ImGui::TextWrapped("Layout preferences: %s", session.GetLayoutError().c_str());
				if (!recentError.empty())
					ImGui::TextWrapped("Recent projects: %s", recentError.c_str());
				ImGui::End();
			}
			ImGui::SetNextWindowPos({viewport->WorkPos.x, viewport->WorkPos.y + viewport->WorkSize.y - statusHeight});
			ImGui::SetNextWindowSize({viewport->WorkSize.x, statusHeight});
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImGui::GetStyle().FramePadding);
			ImGui::Begin("##AsterStatus", nullptr,
						 barFlags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
			chrome.DrawStatus(makeChromeState(exporting));
			ImGui::End();
			ImGui::PopStyleVar();
			if (showStartup)
			{
				ImGui::SetNextWindowPos({viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
										 viewport->WorkPos.y + viewport->WorkSize.y * 0.5f},
										ImGuiCond_Appearing, {0.5f, 0.5f});
				ImGui::SetNextWindowSize({650, 390}, ImGuiCond_FirstUseEver);
				if (ImGui::Begin("Welcome to Aster", &showStartup, ImGuiWindowFlags_NoDocking))
				{
					ImGui::TextUnformatted("ASTER");
					ImGui::TextUnformatted("Create a project or open an existing one to begin.");
					ImGui::BeginDisabled(document.IsTransactionActive() ||
										 play.GetState() != Aster::PlayState::Stopped || exporting);
					if (ImGui::Button("New Project"))
						requestCreateProject = true;
					ImGui::SameLine();
					if (ImGui::Button("Open Project..."))
						chooseProject();
					ImGui::SeparatorText("Recent projects");
					if (recentProjects.GetProjects().empty())
						ImGui::TextDisabled("Your opened projects will appear here.");
					int recentIndex = 0;
					for (const auto& path : recentProjects.GetProjects())
					{
						ImGui::PushID(recentIndex++);
						const auto text = Aster::PathToUTF8(path);
						if (ImGui::Selectable(text.c_str()))
							requestedProject = path;
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("%s", text.c_str());
						ImGui::PopID();
					}
					ImGui::EndDisabled();
					ImGui::TextWrapped("%s", status.c_str());
				}
				ImGui::End();
			}
			session.SetAppearance(appearance);
			gizmo.EndFrame(document);
			auto verification = smoke && frame == 0 ? renderer.PrepareReadback(true) : Aster::GuiReadbackTest{};
			ImGui::Render();
			graphics.Present({0.035f, 0.04f, 0.055f, 1},
							 [&](auto* commands, auto* framebuffer)
							 {
								 sceneViewport.Draw(commands);
								 renderer.Draw(commands, framebuffer, *ImGui::GetDrawData());
							 });
			session.SaveLayout();
			++frame;
			if (smoke)
			{
				if (!viewportError.empty())
					throw std::runtime_error(viewportError);
				if (frame == 1)
					renderer.VerifyReadback(verification);
				if (frame == 1)
					addEntity();
				if (frame == 2 && (!document.CanUndo() || !document.Undo() || !document.Redo()))
					throw std::runtime_error("Editor history smoke failed");
				if (frame == 3)
				{
					window.Resize(960, 640);
					sceneViewport.Navigate({2, 1}, {1, -1}, 0.5f);
				}
				if (frame == 4)
					sceneViewport.FrameAll();
				if (frame == 8)
					break;
				if (std::chrono::steady_clock::now() > deadline)
					throw std::runtime_error("Editor smoke test timed out");
			}
		}
		play.Stop();
		if (graphics.GetErrorCount())
			throw std::runtime_error("Editor graphics validation errors");
		std::cout << "Aster editor closed cleanly\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		Aster::ReportEditorError(error.what());
		return 1;
	}
}
