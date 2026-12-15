#include "Aster/Editor/GameplayFocus.h"
#include <imgui.h>
#include <imgui_internal.h>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Gameplay focus check failed at line " + std::to_string(location.line()));
	}
	struct Context
	{
		ImGuiContext* Previous = ImGui::GetCurrentContext();
		ImGuiContext* Owned = ImGui::CreateContext();
		Context()
		{
			auto& io = ImGui::GetIO();
			io.IniFilename = nullptr;
			io.DisplaySize = {640, 480};
			io.DeltaTime = 1.0f / 60;
			io.ConfigInputTrickleEventQueue = false;
			unsigned char* pixels = nullptr;
			int width = 0, height = 0;
			io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
		}
		~Context()
		{
			ImGui::DestroyContext(Owned);
			ImGui::SetCurrentContext(Previous);
		}
		Context(const Context&) = delete;
		Context& operator=(const Context&) = delete;
	};
}

int main()
{
	try
	{
		Aster::GameplayFocus focus;
		Aster::InputState native, routed;
		focus.Route(routed, native);
		Check(!routed.IsFocused() && !focus.Capture(native, false));
		Check(focus.Capture(native, true));
		native.SetKey(Aster::Key::Right, true);
		native.SetViewport({{100, 100}, {400, 300}, glm::mat4(1)});
		native.SetCursorPosition({200, 200});
		native.SetMouseButton(Aster::MouseButton::Right, true);
		focus.Route(routed, native);
		Check(routed.IsFocused() && routed.WasKeyPressed(Aster::Key::Right));
		Check(routed.GetCursorRay().has_value() && routed.WasMousePressed(Aster::MouseButton::Right));
		native.SetCursorPosition({0, 0});
		focus.Route(routed, native);
		Check(!routed.GetCursorRay());
		native.SetCursorPosition({200, 200});
		native.EndTick();
		for (int frame = 0; frame < 10; ++frame)
		{
			focus.Update(native, true, false);
			focus.Route(routed, native);
			Check(focus.IsCaptured() && routed.IsKeyDown(Aster::Key::Right) &&
				  !routed.WasKeyPressed(Aster::Key::Right));
		}
		native.SetKey(Aster::Key::Right, false);
		native.SetKey(Aster::Key::D, true);
		focus.Route(routed, native);
		Check(routed.WasKeyReleased(Aster::Key::Right) && routed.WasKeyPressed(Aster::Key::D));
		native.SetKey(Aster::Key::Escape, true);
		focus.Update(native, true, false);
		focus.Route(routed, native);
		Check(!focus.IsCaptured() && !routed.IsFocused() && routed.WasKeyReleased(Aster::Key::D));
		Check(!routed.GetCursorRay());
		Check(native.IsKeyDown(Aster::Key::D) && !focus.Capture(native, true));
		routed.EndTick();
		focus.Route(routed, native);
		Check(!routed.WasKeyReleased(Aster::Key::D));
		native.SetKey(Aster::Key::Escape, false);
		native.EndTick();
		Check(focus.Capture(native, true));
		focus.Update(native, true, true);
		Check(!focus.IsCaptured());
		Check(focus.Capture(native, true));
		native.SetFocused(false);
		focus.Update(native, true, false);
		Check(!focus.IsCaptured() && !focus.Capture(native, true));
		native.SetFocused(true);
		focus.Update(native, true, false);
		Check(!focus.IsCaptured()); // Application focus alone does not recapture.
		Check(focus.Capture(native, true));
		focus.Update(native, false, false); // Pause/stop/fault release input.
		Check(!focus.IsCaptured());
		if (!ImGui::GetCurrentContext())
		{
			bool rejected = false;
			try
			{
				focus.ApplyNavigation();
			}
			catch (const std::logic_error&)
			{
				rejected = true;
			}
			Check(rejected);
		}
		Context context;
		auto& io = ImGui::GetIO();
		ImGuiID first = 0, second = 0;
		auto frame = [&](bool initial = false)
		{
			focus.ApplyNavigation();
			ImGui::NewFrame();
			ImGui::SetNextWindowPos({0, 0});
			ImGui::SetNextWindowSize({600, 400});
			ImGui::Begin("Editor controls");
			if (initial)
				ImGui::SetKeyboardFocusHere();
			first = ImGui::GetID("First");
			bool activated = ImGui::Button("First");
			ImGui::SameLine();
			second = ImGui::GetID("Second");
			activated |= ImGui::Button("Second");
			ImGui::End();
			ImGui::Render();
			return activated;
		};
		frame(true);
		frame();
		Check(ImGui::GetCurrentContext()->NavId == first);
		Check(focus.Capture(native, true));
		for (int repeat = 0; repeat < 4; ++repeat)
		{
			for (auto key : {ImGuiKey_RightArrow, ImGuiKey_D, ImGuiKey_Space, ImGuiKey_Enter})
			{
				io.AddKeyEvent(key, true);
				Check(!frame());
				io.AddKeyEvent(key, false);
				Check(!frame());
				Check(ImGui::GetCurrentContext()->NavId == first);
			}
		}
		focus.Release();
		io.AddKeyEvent(ImGuiKey_RightArrow, true);
		frame();
		io.AddKeyEvent(ImGuiKey_RightArrow, false);
		frame();
		Check(ImGui::GetCurrentContext()->NavId == second);
		io.AddKeyEvent(ImGuiKey_Space, true);
		bool activated = frame();
		io.AddKeyEvent(ImGuiKey_Space, false);
		activated |= frame();
		Check(activated);
		// Real ImGui window stacking: geometry alone cannot identify an occluded game image.
		auto pointerFrame = [&](bool overlay)
		{
			io.AddMousePosEvent(100, 100);
			ImGui::NewFrame();
			const bool over = focus.IsPointerOverViewport("Game image");
			ImGui::SetNextWindowPos({0, 0});
			ImGui::SetNextWindowSize({400, 300});
			ImGui::Begin("Game image");
			ImGui::Dummy({300, 200});
			ImGui::End();
			if (overlay)
			{
				ImGui::SetNextWindowPos({50, 50});
				ImGui::SetNextWindowSize({200, 150});
				ImGui::Begin("Covering panel");
				ImGui::TextUnformatted("Editor UI");
				ImGui::End();
			}
			ImGui::Render();
			return over;
		};
		pointerFrame(false);
		pointerFrame(false);
		Check(pointerFrame(false));
		pointerFrame(true);
		pointerFrame(true);
		Check(!pointerFrame(true));
		std::cout << "Persistent gameplay capture, releases and real ImGui navigation isolation passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
