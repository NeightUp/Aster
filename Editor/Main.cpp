#include "Aster/Editor/GuiRenderer.h"
#include "Aster/Editor/ProjectDocument.h"
#include "Aster/Editor/SceneDocument.h"
#include "Aster/Platform/Window.h"
#include "Aster/Renderer/VulkanContext.h"
#include <array>
#include <chrono>
#include <cstring>
#include <imgui_impl_glfw.h>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string_view>

namespace
{
	class GuiSession
	{
	public:
		explicit GuiSession(GLFWwindow* window)
		{
			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			ImGui::GetIO().IniFilename = nullptr;
			ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;
			ImGui::StyleColorsDark();
			if (!ImGui_ImplGlfw_InitForVulkan(window, true))
			{
				ImGui::DestroyContext();
				throw std::runtime_error("Editor platform initialization failed");
			}
		}
		~GuiSession()
		{
			ImGui_ImplGlfw_Shutdown();
			ImGui::DestroyContext();
		}
		GuiSession(const GuiSession&) = delete;
		GuiSession& operator=(const GuiSession&) = delete;
	};
}

int main(int argc, char** argv)
{
	try
	{
		bool smoke = false, validation = false;
		std::string projectPath;
		for (int index = 1; index < argc; ++index)
		{
			std::string_view argument(argv[index]);
			if (argument == "--smoke")
				smoke = true;
			else if (argument == "--require-validation")
				validation = true;
			else if (argument == "--project" && index + 1 < argc)
				projectPath = argv[++index];
			else
				throw std::invalid_argument("Usage: AsterEditor [--smoke] [--require-validation] [--project manifest]");
		}
		Aster::ProjectDocument project;
		if (!projectPath.empty())
			project.Open(projectPath);
		Aster::Window window({1280, 800, "Aster Editor"});
		Aster::VulkanContext graphics(&window, {validation});
		GuiSession session(window.GetNativeHandle());
		Aster::GuiRenderer renderer(graphics.GetRHIDevice());
		auto& document = project.GetDocument();
		std::array<char, 4096> projectInput{};
		if (projectPath.size() < projectInput.size())
			std::memcpy(projectInput.data(), projectPath.data(), projectPath.size());
		std::string selection;
		std::string status = "Ready";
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
		while (running)
		{
			window.PollEvents();
			const bool closeRequested = window.ShouldClose();
			if (closeRequested && !project.IsModified())
				break;
			if (closeRequested)
				window.SetShouldClose(false);
			ImGui_ImplGlfw_NewFrame();
			ImGui::NewFrame();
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
			ImGui::DockSpaceOverViewport();
			const auto* viewport = ImGui::GetMainViewport();
			auto place = [&](float x, float y, float width, float height)
			{
				ImGui::SetNextWindowPos(
					{viewport->WorkPos.x + x * viewport->WorkSize.x, viewport->WorkPos.y + y * viewport->WorkSize.y},
					ImGuiCond_FirstUseEver);
				ImGui::SetNextWindowSize({width * viewport->WorkSize.x, height * viewport->WorkSize.y},
										 ImGuiCond_FirstUseEver);
			};
			place(0, 0, 1, 0.25f);
			ImGui::Begin("Scene");
			ImGui::TextUnformatted("Aster scene document");
			ImGui::Text("Project: %s%s", project.IsOpen() ? project.GetName().c_str() : "Untitled",
						project.IsModified() ? " *" : "");
			ImGui::SetNextItemWidth(400);
			ImGui::InputText("Project file", projectInput.data(), projectInput.size());
			ImGui::SameLine();
			if (ImGui::Button("Open"))
			{
				if (project.IsModified())
					ImGui::OpenPopup("Discard unsaved changes?");
				else
				{
					try
					{
						project.Open(projectInput.data());
						selection.clear();
						status = "Project opened";
					}
					catch (const std::exception& error)
					{
						status = error.what();
					}
				}
			}
			if (ImGui::BeginPopupModal("Discard unsaved changes?", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			{
				ImGui::TextUnformatted("Opening another project will discard unsaved scene changes.");
				if (ImGui::Button("Discard and open"))
				{
					try
					{
						project.Open(projectInput.data());
						selection.clear();
						status = "Project opened";
					}
					catch (const std::exception& error)
					{
						status = error.what();
					}
					ImGui::CloseCurrentPopup();
				}
				ImGui::SameLine();
				if (ImGui::Button("Cancel"))
					ImGui::CloseCurrentPopup();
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
			ImGui::BeginDisabled(!document.CanUndo());
			if (ImGui::Button("Undo"))
				document.Undo();
			ImGui::EndDisabled();
			ImGui::SameLine();
			ImGui::BeginDisabled(!document.CanRedo());
			if (ImGui::Button("Redo"))
				document.Redo();
			ImGui::EndDisabled();
			ImGui::Text("Entities: %zu", document.GetScene().GetEntities().size());
			if (ImGui::Button("Add entity"))
				addEntity();
			ImGui::End();
			auto snapshot = nlohmann::json::parse(document.Save());
			place(0, 0.25f, 0.25f, 0.55f);
			ImGui::Begin("Hierarchy");
			for (const auto& entity : snapshot["entities"])
			{
				const auto id = entity["id"].get<std::string>();
				const auto& components = entity["components"];
				std::string name =
					components.contains("Tag") ? components["Tag"]["name"].get<std::string>() : "Untagged";
				if (ImGui::Selectable((name + "##" + id).c_str(), selection == id))
					selection = id;
			}
			ImGui::End();
			place(0.7f, 0.25f, 0.3f, 0.55f);
			ImGui::Begin("Inspector");
			for (size_t index = 0; index < snapshot["entities"].size(); ++index)
			{
				const auto& entity = snapshot["entities"][index];
				if (entity["id"] != selection)
					continue;
				ImGui::TextWrapped("%s", selection.c_str());
				const auto prefix = "/entities/" + std::to_string(index);
				const auto& components = entity["components"];
				if (components.contains("Tag"))
				{
					std::array<char, 1024> name{};
					const auto value = components["Tag"]["name"].get<std::string>();
					if (value.size() < name.size())
					{
						std::memcpy(name.data(), value.data(), value.size());
						if (ImGui::InputText("Name", name.data(), name.size(), ImGuiInputTextFlags_EnterReturnsTrue))
							apply(nlohmann::json::array({{{"op", "replace"},
														  {"path", prefix + "/components/Tag/name"},
														  {"value", name.data()}}}));
					}
					else
						ImGui::TextUnformatted("Name exceeds inline editor capacity");
				}
				if (components.contains("Transform"))
					for (const char* field : {"position", "scale"})
					{
						auto value = components["Transform"][field].get<std::array<float, 3>>();
						if (ImGui::InputFloat3(field, value.data(), "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
							apply(nlohmann::json::array({{{"op", "replace"},
														  {"path", prefix + "/components/Transform/" + field},
														  {"value", value}}}));
					}
				if (ImGui::Button("Delete entity"))
				{
					apply(nlohmann::json::array({{{"op", "remove"}, {"path", prefix}}}));
					selection.clear();
				}
				break;
			}
			ImGui::End();
			place(0, 0.8f, 1, 0.2f);
			ImGui::Begin("Diagnostics");
			ImGui::TextUnformatted(graphics.GetDeviceName().c_str());
			ImGui::TextUnformatted(status.c_str());
			ImGui::End();
			ImGui::Render();
			graphics.Present({0.035f, 0.04f, 0.055f, 1}, [&](auto* commands, auto* framebuffer)
							 { renderer.Draw(commands, framebuffer, *ImGui::GetDrawData()); });
			++frame;
			if (smoke)
			{
				if (frame == 1)
					renderer.VerifyReadback();
				if (frame == 1)
					addEntity();
				if (frame == 2 && (!document.CanUndo() || !document.Undo() || !document.Redo()))
					throw std::runtime_error("Editor history smoke failed");
				if (frame == 3)
					window.Resize(960, 640);
				if (frame == 8)
					break;
				if (std::chrono::steady_clock::now() > deadline)
					throw std::runtime_error("Editor smoke test timed out");
			}
		}
		if (graphics.GetErrorCount())
			throw std::runtime_error("Editor graphics validation errors");
		std::cout << "Aster editor closed cleanly\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
