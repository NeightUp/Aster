#include "Aster/Editor/ViewportTools.h"
#include "Aster/Scene/CameraComponent.h"
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui_internal.h>
#include <iostream>
#include <limits>
#include <source_location>
#include <stdexcept>
#include <string>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Viewport tools check failed at " + std::to_string(location.line()));
	}
	template <typename Function>
	void Reject(Function function)
	{
		try
		{
			function();
		}
		catch (const std::exception&)
		{
			return;
		}
		throw std::runtime_error("Expected viewport tools rejection");
	}
	struct Harness
	{
		ImGuiContext* Previous = ImGui::GetCurrentContext();
		ImGuiContext* Context = ImGui::CreateContext();
		Aster::ViewportTools Tools;
		bool Editing = true, Gesture = false, Captured = false, Focused = true, Text = false, FocusText = false,
			 Popup = false;
		bool WasFocused = false;
		float Width = 600;
		ImVec2 ViewButton{};
		char Buffer[64]{};
		Harness()
		{
			ImGui::SetCurrentContext(Context);
			auto& io = ImGui::GetIO();
			io.IniFilename = nullptr;
			io.DisplaySize = {800, 800};
			io.DeltaTime = 1.0f / 60;
			io.ConfigInputTrickleEventQueue = false;
			io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
			unsigned char* pixels;
			int width, height;
			io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
			Frame();
			Frame();
		}
		~Harness()
		{
			ImGui::DestroyContext(Context);
			ImGui::SetCurrentContext(Previous);
		}
		Aster::ViewportToolRequests Frame()
		{
			ImGui::NewFrame();
			if (!Focused)
			{
				ImGui::SetNextWindowFocus();
				ImGui::Begin("Other");
				ImGui::End();
			}
			ImGui::SetNextWindowPos({0, 0});
			ImGui::SetNextWindowSize({Width, 700});
			if (Focused && !WasFocused)
				ImGui::SetNextWindowFocus();
			WasFocused = Focused;
			ImGui::Begin("Viewport");
			if (Text)
			{
				if (FocusText)
				{
					ImGui::SetKeyboardFocusHere();
					FocusText = false;
				}
				ImGui::InputText("Text", Buffer, sizeof(Buffer));
			}
			if (Popup)
				ImGui::OpenPopup("OtherPopup");
			auto result = Tools.Draw(Aster::GizmoOperation::Translate, false, Editing, Gesture, Captured);
			ViewButton = ImGui::GetItemRectMin();
			if (ImGui::BeginPopup("OtherPopup"))
			{
				ImGui::TextUnformatted("Popup");
				ImGui::EndPopup();
			}
			// Wrapped controls must fit a narrow viewport instead of creating horizontal overflow.
			Check(ImGui::GetItemRectMax().x <= Width);
			ImGui::End();
			ImGui::Render();
			return result;
		}
		Aster::ViewportToolRequests Key(ImGuiKey key)
		{
			ImGui::GetIO().AddKeyEvent(key, true);
			auto result = Frame();
			ImGui::GetIO().AddKeyEvent(key, false);
			Frame();
			return result;
		}
		Aster::ViewportToolRequests Click(ImVec2 point)
		{
			auto& io = ImGui::GetIO();
			io.AddMousePosEvent(point.x, point.y);
			Frame();
			io.AddMouseButtonEvent(0, true);
			Frame();
			io.AddMouseButtonEvent(0, false);
			return Frame();
		}
	};
}
int main()
{
	try
	{
		const glm::mat4 identity(1);
		const glm::vec2 position{10, 20}, size{200, 100};
		auto clip = [&](glm::vec3 first, glm::vec3 last)
		{ return Aster::ProjectGuideSegment(identity, first, last, position, size); };
		const auto horizontal = clip({-2, 0, .5f}, {2, 0, .5f});
		Check(horizontal && (*horizontal)[0] == glm::vec2(10, 70) && (*horizontal)[1] == glm::vec2(210, 70));
		Check(!clip({0, 0, -1}, {1, 1, -.1f}) && !clip({0, 0, 2}, {1, 1, 3}));
		Check(!clip({2, 0, .5f}, {3, 0, .5f}));
		const auto near = clip({-1, 0, -1}, {1, 0, 1});
		Check(near && (*near)[0] == glm::vec2(110, 70));
		const float nan = std::numeric_limits<float>::quiet_NaN();
		Reject([&] { clip({nan, 0, 0}, {0, 0, 0}); });
		Reject([&] { Aster::ProjectGuideSegment(identity, {}, {}, {}, {0, 1}); });
		auto invalid = identity;
		invalid[0][0] = nan;
		Reject([&] { Aster::ProjectGuideSegment(invalid, {}, {}, {}, {1, 1}); });
		const auto projection = Aster::CameraComponent{}.GetProjection(2);
		const auto view = glm::lookAtRH(glm::vec3(0, 3, 6), glm::vec3(0), glm::vec3(0, 1, 0));
		Check(!Aster::ProjectGuideSegment(projection, {0, 0, 1}, {0, 0, 2}, position, size));
		Check(Aster::ProjectGuideSegment(projection, {0, 0, 1}, {0, 0, -2}, position, size).has_value());
		// Repeated boundary crossings remain finite and contained, including behind-camera starts.
		for (int index = -100; index <= 100; ++index)
		{
			const auto line = Aster::ProjectGuideSegment(projection * view, {float(index), -2, 10},
														 {-float(index), 2, -10}, position, size);
			if (line)
				for (const auto point : *line)
					Check(std::isfinite(point.x) && std::isfinite(point.y) && point.x >= 10 && point.x <= 210 &&
						  point.y >= 20 && point.y <= 120);
		}
		Aster::ViewportTools withoutContext;
		Reject([&] { withoutContext.Draw(Aster::GizmoOperation::Translate, false, true, false, false); });
		Harness harness;
		Check(harness.Key(ImGuiKey_E).Operation == Aster::GizmoOperation::Rotate);
		Check(harness.Key(ImGuiKey_R).Operation == Aster::GizmoOperation::Scale);
		Check(harness.Key(ImGuiKey_W).Operation == Aster::GizmoOperation::Translate);
		Check(harness.Key(ImGuiKey_F).FrameAll);
		for (bool* blocked : {&harness.Gesture, &harness.Captured})
		{
			*blocked = true;
			Check(!harness.Key(ImGuiKey_E).Operation && !harness.Key(ImGuiKey_F).FrameAll);
			*blocked = false;
		}
		harness.Editing = false;
		Check(!harness.Key(ImGuiKey_E).Operation && !harness.Key(ImGuiKey_F).FrameAll);
		harness.Editing = true;
		harness.Focused = false;
		harness.Frame();
		Check(!harness.Key(ImGuiKey_R).Operation);
		harness.Focused = true;
		harness.Text = harness.FocusText = true;
		harness.Frame();
		harness.Frame();
		harness.Frame();
		Check(ImGui::GetIO().WantTextInput);
		Check(!harness.Key(ImGuiKey_E).Operation && !harness.Key(ImGuiKey_F).FrameAll);
		harness.Text = false;
		ImGui::ClearActiveID();
		harness.Frame();
		harness.Frame();
		harness.Popup = true;
		Check(!harness.Key(ImGuiKey_R).Operation);
		ImGui::NewFrame();
		ImGui::Begin("Overlay");
		Reject([&] { harness.Tools.Draw(static_cast<Aster::GizmoOperation>(99), false, true, false, false); });
		Aster::ViewportGuides guides;
		guides.Grid = true;
		const auto disabled = Aster::DrawViewportGuides(view, projection, {}, 6, position, size, guides, false);
		Check(disabled.GridSegments == 0 && !disabled.OriginVisible && !disabled.OrientationDrawn);
		const auto enabled = Aster::DrawViewportGuides(view, projection, {}, 6, {0, 0}, {600, 400}, guides, true);
		Check(enabled.GridSegments > 0 && enabled.GridSegments <= 82 && enabled.OriginVisible &&
			  enabled.OrientationDrawn);
		const auto tiny = Aster::DrawViewportGuides(view, projection, {}, 6, {0, 0}, {1, 1}, guides, true);
		Check(!tiny.OrientationDrawn);
		const auto grazing = Aster::DrawViewportGuides(identity, projection, {}, 6, position, size, guides, true);
		Check(grazing.GridSegments == 0);
		const auto behind = Aster::DrawViewportGuides(glm::translate(identity, glm::vec3(0, 0, 5)), projection, {}, 6,
													  position, size, guides, true);
		Check(!behind.OriginVisible);
		const auto clipDepth = ImGui::GetWindowDrawList()->_ClipRectStack.Size;
		auto enormous = identity;
		enormous[0][0] = std::numeric_limits<float>::max();
		Reject([&] { Aster::DrawViewportGuides(enormous, enormous, {}, 6, position, size, guides, true); });
		Check(ImGui::GetWindowDrawList()->_ClipRectStack.Size == clipDepth);
		Reject([&] { Aster::DrawViewportGuides(view, projection, {}, nan, position, size, guides, true); });
		Reject([&] { Aster::DrawViewportGuides(view, projection, {}, .0001f, position, size, guides, true); });
		ImGui::End();
		ImGui::Render();
		harness.Popup = false;
		// Close the popup through its owning context before measuring toolbar wrapping.
		ImGui::ClosePopupsOverWindow(nullptr, false);
		harness.Width = 150;
		harness.Frame();
		harness.Frame();
		{
			Harness menu;
			menu.Click({menu.ViewButton.x + 15, menu.ViewButton.y + 8});
			menu.Frame();
			Check(!menu.Context->OpenPopupStack.empty());
			const auto* popup = menu.Context->OpenPopupStack.back().Window;
			Check(popup != nullptr);
			const auto preset = menu.Click(
				{popup->Pos.x + 30, popup->Pos.y + ImGui::GetStyle().WindowPadding.y + ImGui::GetFrameHeight() +
										ImGui::GetStyle().ItemSpacing.y + ImGui::GetTextLineHeight() / 2});
			Check(preset.EditorOrientation == glm::vec2(0.65f, 0.5f));
		}
		std::cout << "Viewport clipping, guides and focused editor shortcuts passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
