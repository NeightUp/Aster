#include "Aster/Editor/EditorAppearance.h"
#include <cmath>
#include <imgui_internal.h>
#include <stdexcept>

namespace Aster
{
	void ValidateEditorAppearance(const EditorAppearance& appearance)
	{
		if (!std::isfinite(appearance.Scale) || appearance.Scale < 0.75f || appearance.Scale > 2.0f)
			throw std::invalid_argument("Editor interface scale must be between 75% and 200%");
	}
	void ApplyEditorAppearance(const EditorAppearance& appearance)
	{
		ValidateEditorAppearance(appearance);
		if (!ImGui::GetCurrentContext())
			throw std::logic_error("Editor appearance requires a live ImGui context");
		if (ImGui::GetCurrentContext()->WithinFrameScope)
			throw std::logic_error("Apply editor appearance outside an ImGui frame");
		ImGuiStyle style;
		ImGui::StyleColorsDark(&style);
		style.WindowPadding = {10, 8};
		style.FramePadding = {6, 4};
		style.ItemSpacing = {7, 5};
		style.WindowRounding = style.PopupRounding = 4;
		style.FrameRounding = style.GrabRounding = 3;
		style.TabRounding = 3;
		style.WindowBorderSize = style.PopupBorderSize = 1;
		auto* colors = style.Colors;
		colors[ImGuiCol_Text] = {0.88f, 0.90f, 0.93f, 1};
		colors[ImGuiCol_TextDisabled] = {0.49f, 0.53f, 0.59f, 1};
		colors[ImGuiCol_WindowBg] = {0.09f, 0.10f, 0.12f, 1};
		colors[ImGuiCol_ChildBg] = {0.075f, 0.085f, 0.10f, 1};
		colors[ImGuiCol_PopupBg] = {0.11f, 0.125f, 0.15f, 1};
		colors[ImGuiCol_Border] = {0.21f, 0.24f, 0.28f, 1};
		colors[ImGuiCol_FrameBg] = {0.14f, 0.16f, 0.19f, 1};
		colors[ImGuiCol_FrameBgHovered] = {0.20f, 0.25f, 0.31f, 1};
		colors[ImGuiCol_FrameBgActive] = {0.21f, 0.31f, 0.43f, 1};
		colors[ImGuiCol_TitleBg] = {0.075f, 0.085f, 0.10f, 1};
		colors[ImGuiCol_TitleBgActive] = {0.13f, 0.17f, 0.22f, 1};
		colors[ImGuiCol_MenuBarBg] = {0.075f, 0.085f, 0.10f, 1};
		colors[ImGuiCol_Button] = {0.17f, 0.21f, 0.26f, 1};
		colors[ImGuiCol_ButtonHovered] = {0.22f, 0.35f, 0.49f, 1};
		colors[ImGuiCol_ButtonActive] = {0.23f, 0.43f, 0.63f, 1};
		colors[ImGuiCol_Header] = {0.16f, 0.23f, 0.31f, 1};
		colors[ImGuiCol_HeaderHovered] = {0.19f, 0.33f, 0.48f, 1};
		colors[ImGuiCol_HeaderActive] = {0.22f, 0.40f, 0.59f, 1};
		colors[ImGuiCol_Tab] = {0.12f, 0.15f, 0.19f, 1};
		colors[ImGuiCol_TabSelected] = {0.19f, 0.27f, 0.36f, 1};
		colors[ImGuiCol_TabHovered] = {0.22f, 0.37f, 0.53f, 1};
		colors[ImGuiCol_CheckMark] = colors[ImGuiCol_SliderGrab] = {0.38f, 0.64f, 0.89f, 1};
		colors[ImGuiCol_NavCursor] = {0.42f, 0.70f, 0.96f, 1};
		colors[ImGuiCol_DockingPreview] = {0.30f, 0.56f, 0.82f, 0.45f};
		style.ScaleAllSizes(appearance.Scale);
		style.FontSizeBase = 14;
		style.FontScaleMain = appearance.Scale;
		ImGui::GetStyle() = style;
	}
}
