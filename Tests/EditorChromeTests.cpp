#include "Aster/Editor/EditorChrome.h"
#include "Aster/Editor/EditorWorkspace.h"
#include <array>
#include <cmath>
#include <imgui_internal.h>
#include <iostream>
#include <limits>
#include <source_location>
#include <stdexcept>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Editor chrome check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected editor chrome rejection");
	}
	struct Harness
	{
		ImGuiContext* Previous = ImGui::GetCurrentContext();
		ImGuiContext* Context = ImGui::CreateContext();
		Aster::EditorChrome Chrome;
		Aster::EditorAppearance Appearance;
		Aster::EditorChromeState State;
		std::array<char, 64> Text{};
		bool Editing = false, FocusText = false;
		Harness()
		{
			ImGui::SetCurrentContext(Context);
			auto& io = ImGui::GetIO();
			io.IniFilename = nullptr;
			io.DisplaySize = {1280, 800};
			io.DeltaTime = 1.0f / 60;
			io.ConfigInputTrickleEventQueue = false;
			io.ConfigMacOSXBehaviors = false;
			io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;
			unsigned char* pixels = nullptr;
			int width = 0, height = 0;
			io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
			Aster::ApplyEditorAppearance(Appearance);
			State.CanEdit = State.CanSave = State.CanUndo = State.CanRedo = State.CanPlay = true;
			State.ProjectName = "Test project";
			State.DeviceName = "Test device";
			Frame();
			Frame();
		}
		~Harness()
		{
			ImGui::DestroyContext(Context);
			ImGui::SetCurrentContext(Previous);
		}
		Aster::EditorRequests Frame(bool geometry = false)
		{
			ImGui::NewFrame();
			Aster::EditorRequests requests;
			Chrome.DrawMenus(State, Appearance, requests);
			if (geometry)
			{
				const float top = Aster::EditorChrome::GetToolbarHeight();
				const float bottom = Aster::EditorChrome::GetStatusHeight();
				Aster::DrawEditorWorkspace(true, top, bottom);
				const auto* viewport = ImGui::GetMainViewport();
				for (const char* name : {"Hierarchy", "Inspector", "Viewport", "Assets", "Diagnostics"})
				{
					ImGui::Begin(name);
					Check(ImGui::IsWindowDocked());
					const auto position = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
					Check(position.y >= viewport->WorkPos.y + top - 1);
					Check(position.y + size.y <= viewport->WorkPos.y + viewport->WorkSize.y - bottom + 1);
					ImGui::End();
				}
				ImGui::Begin("Toolbar");
				Chrome.DrawToolbar(State, requests);
				Chrome.DrawStatus(State);
				ImGui::End();
			}
			if (Editing)
			{
				ImGui::Begin("Text editing");
				if (FocusText)
				{
					ImGui::SetKeyboardFocusHere();
					FocusText = false;
				}
				ImGui::InputText("Text", Text.data(), Text.size());
				ImGui::End();
			}
			ImGui::Render();
			return requests;
		}
		Aster::EditorRequests Key(ImGuiKey key, ImGuiKey modifier = ImGuiKey_None)
		{
			auto& io = ImGui::GetIO();
			if (modifier != ImGuiKey_None)
				io.AddKeyEvent(modifier, true);
			io.AddKeyEvent(key, true);
			const auto requests = Frame();
			io.AddKeyEvent(key, false);
			if (modifier != ImGuiKey_None)
				io.AddKeyEvent(modifier, false);
			Frame();
			return requests;
		}
		bool ClickNewProject()
		{
			auto& io = ImGui::GetIO();
			const auto click = [&](ImVec2 position)
			{
				io.AddMousePosEvent(position.x, position.y);
				Frame();
				io.AddMouseButtonEvent(0, true);
				const auto down = Frame();
				io.AddMouseButtonEvent(0, false);
				const auto up = Frame();
				return down.NewProject || up.NewProject;
			};
			const auto* bar = ImGui::FindWindowByName("##MainMenuBar");
			Check(bar != nullptr);
			click({bar->Pos.x + 20, bar->Pos.y + bar->Size.y * 0.5f});
			Frame();
			Check(!Context->OpenPopupStack.empty());
			const auto* popup = Context->OpenPopupStack.back().Window;
			Check(popup != nullptr);
			return click(
				{popup->Pos.x + 30, popup->Pos.y + ImGui::GetStyle().WindowPadding.y + ImGui::GetFontSize() * 0.5f});
		}
	};
}

int main()
{
	try
	{
		Aster::EditorAppearance appearance;
		Reject([&] { Aster::ApplyEditorAppearance(appearance); });
		Reject([] { Aster::EditorChrome::GetToolbarHeight(); });
		Reject([] { Aster::EditorChrome::IsModalHostReady(); });
		Reject([] { Aster::DrawEditorWorkspace(); });
		Harness h;
		Check(h.ClickNewProject());
		h.State.CanEdit = false;
		Check(!h.ClickNewProject());
		h.Key(ImGuiKey_Escape);
		Check(h.Context->OpenPopupStack.empty());
		h.State.CanEdit = true;
		h.Frame();
		h.Frame();
		Check(h.Key(ImGuiKey_S, ImGuiMod_Ctrl).Save);
		Check(h.Key(ImGuiKey_O, ImGuiMod_Ctrl).OpenProject);
		Check(h.Key(ImGuiKey_N, ImGuiMod_Ctrl).NewProject);
		Check(h.Key(ImGuiKey_Z, ImGuiMod_Ctrl).Undo);
		Check(h.Key(ImGuiKey_Y, ImGuiMod_Ctrl).Redo);
		Check(h.Key(ImGuiKey_F5).Playback == "start");
		h.State.CanPlay = false;
		h.State.CanResume = true;
		h.Frame();
		h.Frame();
		Check(h.Key(ImGuiKey_F5).Playback == "resume");
		h.State.CanResume = false;
		h.State.CanPause = h.State.CanStop = true;
		h.Frame();
		h.Frame();
		Check(h.Key(ImGuiKey_F6).Playback == "pause");
		Check(h.Key(ImGuiKey_F5, ImGuiMod_Shift).Playback == "stop");
		h.State.GameplayCaptured = true;
		h.Frame();
		h.Frame();
		Check(!h.Key(ImGuiKey_S, ImGuiMod_Ctrl).Save);
		bool pendingModal = true, shownModal = false, sawAppearingHost = false;
		for (int frame = 0; frame < 4; ++frame)
		{
			ImGui::NewFrame();
			if (pendingModal)
				ImGui::SetNextWindowFocus();
			ImGui::Begin("Deferred modal host");
			if (ImGui::IsWindowAppearing())
			{
				sawAppearingHost = true;
				Check(!Aster::EditorChrome::IsModalHostReady());
			}
			if (pendingModal && Aster::EditorChrome::IsModalHostReady())
			{
				ImGui::OpenPopup("Queued modal");
				pendingModal = false;
			}
			if (ImGui::BeginPopupModal("Queued modal"))
			{
				shownModal = true;
				ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
			}
			ImGui::End();
			ImGui::Render();
		}
		Check(sawAppearingHost && !pendingModal && shownModal);
		Check(!h.Key(ImGuiKey_Z, ImGuiMod_Ctrl).Undo);
		Check(h.Key(ImGuiKey_F6).Playback.empty());
		h.State.GameplayCaptured = false;
		h.Editing = h.FocusText = true;
		h.Frame();
		h.Frame();
		h.Frame();
		Check(ImGui::GetIO().WantTextInput);
		Check(!h.Key(ImGuiKey_Z, ImGuiMod_Ctrl).Undo);
		Check(!h.Key(ImGuiKey_S, ImGuiMod_Ctrl).Save);
		h.Editing = false;
		ImGui::ClearActiveID();
		h.Frame();
		h.Frame();
		h.State.CanSave = h.State.CanUndo = h.State.CanEdit = false;
		Check(!h.Key(ImGuiKey_S, ImGuiMod_Ctrl).Save);
		Check(!h.Key(ImGuiKey_O, ImGuiMod_Ctrl).OpenProject);
		ImGui::GetIO().ConfigMacOSXBehaviors = true;
		h.State.CanSave = true;
		h.Frame();
		h.Frame();
		Check(h.Key(ImGuiKey_S, ImGuiMod_Super).Save);
		Check(!h.Key(ImGuiKey_S, ImGuiMod_Ctrl).Save);
		for (float scale : {0.75f, 1.0f, 1.25f, 1.5f, 2.0f})
		{
			h.Appearance.Scale = scale;
			Aster::ApplyEditorAppearance(h.Appearance);
			const auto padding = ImGui::GetStyle().FramePadding;
			Aster::ApplyEditorAppearance(h.Appearance);
			Check(ImGui::GetStyle().FramePadding.x == padding.x && ImGui::GetStyle().FramePadding.y == padding.y);
			Check(ImGui::GetStyle().FontScaleMain == scale);
			h.Frame(true);
			ImGui::GetIO().DisplaySize = {800, 600};
			h.Frame(true);
		}
		for (float scale :
			 {0.0f, 0.74f, 2.01f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
		{
			appearance.Scale = scale;
			Reject([&] { Aster::ApplyEditorAppearance(appearance); });
		}
		ImGui::NewFrame();
		Reject([&] { Aster::ApplyEditorAppearance(h.Appearance); });
		Reject([] { Aster::DrawEditorWorkspace(false, -1, 0); });
		Aster::DrawEditorWorkspace(false, 10000, 10000); // Tiny/minimized areas stay nonnegative.
		ImGui::Render();
		std::cout << "Editor chrome, shortcut ownership and scale geometry passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
