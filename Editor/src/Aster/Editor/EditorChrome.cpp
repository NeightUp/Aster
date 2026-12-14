#include "Aster/Editor/EditorChrome.h"
#include "Aster/Core/Path.h"
#include <imgui_internal.h>
#include <stdexcept>

namespace Aster
{
	namespace
	{
		void CheckFrame()
		{
			if (!ImGui::GetCurrentContext() || !ImGui::GetCurrentContext()->WithinFrameScope)
				throw std::logic_error("Editor chrome requires an active ImGui frame");
		}
	}
	float EditorChrome::GetToolbarHeight()
	{
		CheckFrame();
		return ImGui::GetFrameHeight() + ImGui::GetStyle().WindowPadding.y * 2 + ImGui::GetStyle().ScrollbarSize;
	}
	float EditorChrome::GetStatusHeight()
	{
		CheckFrame();
		return ImGui::GetTextLineHeight() + ImGui::GetStyle().FramePadding.y * 2;
	}
	bool EditorChrome::IsModalHostReady()
	{
		CheckFrame();
		return !ImGui::IsWindowAppearing();
	}

	void EditorChrome::DrawMenus(const EditorChromeState& state, EditorAppearance& appearance, EditorRequests& requests)
	{
		CheckFrame();
		ValidateEditorAppearance(appearance);
		const bool mac = ImGui::GetIO().ConfigMacOSXBehaviors;
		if (ImGui::BeginMainMenuBar())
		{
			if (ImGui::BeginMenu("File"))
			{
				requests.NewProject |=
					ImGui::MenuItem("New Project...", mac ? "Cmd+N" : "Ctrl+N", false, state.CanEdit);
				requests.OpenProject |=
					ImGui::MenuItem("Open Project...", mac ? "Cmd+O" : "Ctrl+O", false, state.CanEdit);
				if (ImGui::MenuItem("Open by Path...", nullptr, false, state.CanEdit))
				{
					appearance.Project = true;
					requests.ProjectTools = true;
				}
				if (ImGui::BeginMenu("Recent Projects", state.CanEdit && !state.Recents.empty()))
				{
					int index = 0;
					for (const auto& path : state.Recents)
					{
						ImGui::PushID(index++);
						const auto text = PathToUTF8(path);
						if (ImGui::MenuItem(text.c_str()))
							requests.Recent = path;
						if (ImGui::IsItemHovered())
							ImGui::SetTooltip("%s", text.c_str());
						ImGui::PopID();
					}
					ImGui::EndMenu();
				}
				ImGui::Separator();
				requests.Save |= ImGui::MenuItem("Save Scene", mac ? "Cmd+S" : "Ctrl+S", false, state.CanSave);
				requests.Export |= ImGui::MenuItem("Export Game...", nullptr, false, state.CanSave);
				ImGui::Separator();
				requests.Close |= ImGui::MenuItem("Exit");
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Edit"))
			{
				requests.Undo |= ImGui::MenuItem("Undo Scene Change", mac ? "Cmd+Z" : "Ctrl+Z", false, state.CanUndo);
				requests.Redo |=
					ImGui::MenuItem("Redo Scene Change", mac ? "Cmd+Shift+Z" : "Ctrl+Y", false, state.CanRedo);
				ImGui::Separator();
				requests.AddEntity |= ImGui::MenuItem("Add Entity", nullptr, false, state.CanEdit);
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("View"))
			{
				ImGui::MenuItem("Hierarchy", nullptr, &appearance.Hierarchy);
				ImGui::MenuItem("Inspector", nullptr, &appearance.Inspector);
				ImGui::MenuItem("Viewport", nullptr, &appearance.Viewport);
				ImGui::MenuItem("Assets", nullptr, &appearance.Assets);
				ImGui::MenuItem("Diagnostics", nullptr, &appearance.Diagnostics);
				ImGui::MenuItem("Project", nullptr, &appearance.Project);
				if (ImGui::BeginMenu("Interface Scale"))
				{
					for (const int percent : {75, 100, 125, 150, 175, 200})
						if (ImGui::MenuItem((std::to_string(percent) + "%").c_str(), nullptr,
											appearance.Scale == static_cast<float>(percent) / 100))
							appearance.Scale = static_cast<float>(percent) / 100;
					ImGui::EndMenu();
				}
				ImGui::Separator();
				requests.ResetWorkspace |= ImGui::MenuItem("Reset Workspace");
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Project"))
			{
				if (ImGui::MenuItem("Project Tools"))
				{
					appearance.Project = true;
					requests.ProjectTools = true;
				}
				requests.Welcome |= ImGui::MenuItem("Welcome Screen");
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Help"))
			{
				if (ImGui::MenuItem("Keyboard Shortcuts"))
					m_Shortcuts = true;
				if (ImGui::MenuItem("About Aster"))
					m_About = true;
				ImGui::EndMenu();
			}
			ImGui::EndMainMenuBar();
		}
		if (!state.GameplayCaptured && !ImGui::GetIO().WantTextInput)
		{
			const auto shortcut = [](ImGuiKeyChord chord)
			{ return ImGui::Shortcut(chord, ImGuiInputFlags_RouteGlobal); };
			// ImGui maps physical Cmd to semantic Ctrl when macOS behavior is on.
			const auto modifier = ImGuiMod_Ctrl;
			requests.NewProject |= state.CanEdit && shortcut(modifier | ImGuiKey_N);
			requests.OpenProject |= state.CanEdit && shortcut(modifier | ImGuiKey_O);
			requests.Save |= state.CanSave && shortcut(modifier | ImGuiKey_S);
			requests.Undo |= state.CanUndo && shortcut(modifier | ImGuiKey_Z);
			requests.Redo |=
				state.CanRedo && shortcut(mac ? modifier | ImGuiMod_Shift | ImGuiKey_Z : modifier | ImGuiKey_Y);
			if ((state.CanPlay || state.CanResume) && shortcut(ImGuiKey_F5))
				requests.Playback = state.CanPlay ? "start" : "resume";
			if (state.CanStop && shortcut(ImGuiMod_Shift | ImGuiKey_F5))
				requests.Playback = "stop";
			if ((state.CanPause || state.CanResume) && shortcut(ImGuiKey_F6))
				requests.Playback = state.CanPause ? "pause" : "resume";
		}
		if (m_About)
		{
			if (ImGui::Begin("About Aster", &m_About, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDocking))
			{
				ImGui::TextUnformatted("ASTER");
				ImGui::TextUnformatted("C++20 game engine and editor");
				ImGui::TextUnformatted("Build, edit and play in one workspace.");
			}
			ImGui::End();
		}
		if (m_Shortcuts)
		{
			if (ImGui::Begin("Keyboard Shortcuts", &m_Shortcuts,
							 ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDocking))
			{
				ImGui::TextUnformatted("Ctrl/Cmd+N: New project | Ctrl/Cmd+O: Open project");
				ImGui::TextUnformatted("Ctrl/Cmd+S: Save scene | Ctrl/Cmd+Z: Undo scene change");
				ImGui::TextUnformatted("Ctrl+Y / Cmd+Shift+Z: Redo scene change");
				ImGui::TextUnformatted("F5: Play/Resume | F6: Pause/Resume | Shift+F5: Stop");
				ImGui::TextUnformatted("Focused editor viewport: W/E/R Move/Rotate/Scale | F: Frame all");
				ImGui::TextUnformatted("Escape: release gameplay input or cancel a transform drag");
				ImGui::TextUnformatted("Shortcuts yield to text editing and captured gameplay.");
				ImGui::TextUnformatted("Gameplay: click the running image to capture; Esc releases.");
			}
			ImGui::End();
		}
	}

	void EditorChrome::DrawToolbar(const EditorChromeState& state, EditorRequests& requests)
	{
		CheckFrame();
		ImGui::TextColored({0.44f, 0.68f, 0.91f, 1}, "ASTER");
		ImGui::SameLine();
		const auto button = [&](const char* label, bool enabled, std::string_view command)
		{
			ImGui::BeginDisabled(!enabled);
			if (ImGui::Button(label))
				requests.Playback = command;
			ImGui::EndDisabled();
			ImGui::SameLine();
		};
		button(state.CanResume ? "Resume" : "Play", state.CanPlay || state.CanResume,
			   state.CanResume ? "resume" : "start");
		button("Pause", state.CanPause, "pause");
		button("Step", state.CanStep, "step");
		button("Stop", state.CanStop, "stop");
		ImGui::TextUnformatted("|");
		ImGui::SameLine();
		ImGui::Text("%s%s", state.ProjectName.empty() ? "Untitled" : state.ProjectName.c_str(),
					state.Modified ? " *" : "");
	}
	void EditorChrome::DrawStatus(const EditorChromeState& state)
	{
		CheckFrame();
		ImGui::Text("%s | %zu entities | %llu ticks | %s", state.Playback.c_str(), state.Entities,
					static_cast<unsigned long long>(state.PlayTicks), state.DeviceName.c_str());
		if (!state.Status.empty())
		{
			ImGui::SameLine();
			ImGui::TextDisabled("| %s", state.Status.c_str());
		}
	}
}
