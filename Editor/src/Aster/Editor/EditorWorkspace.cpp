#include "Aster/Editor/EditorWorkspace.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <imgui_internal.h>
#include <stdexcept>

namespace Aster
{
	ImGuiID DrawEditorWorkspace(bool reset, float topInset, float bottomInset)
	{
		if (!ImGui::GetCurrentContext() || !ImGui::GetCurrentContext()->WithinFrameScope)
			throw std::logic_error("Editor workspace requires a live ImGui context");
		if (!std::isfinite(topInset) || !std::isfinite(bottomInset) || topInset < 0 || bottomInset < 0)
			throw std::invalid_argument("Editor workspace insets must be finite and nonnegative");
		const auto* viewport = ImGui::GetMainViewport();
		topInset = std::min(topInset, std::max(0.0f, viewport->WorkSize.y - 1));
		bottomInset = std::min(bottomInset, std::max(0.0f, viewport->WorkSize.y - topInset - 1));
		const ImVec2 position{viewport->WorkPos.x, viewport->WorkPos.y + topInset};
		const ImVec2 size{std::max(1.0f, viewport->WorkSize.x),
						  std::max(1.0f, viewport->WorkSize.y - topInset - bottomInset)};
		ImGui::SetNextWindowPos(position);
		ImGui::SetNextWindowSize(size);
		ImGui::SetNextWindowViewport(viewport->ID);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0, 0});
		// Preserve DockSpaceOverViewport's host name/ID so existing saved docking
		// trees migrate into the bounded workspace instead of losing their panels.
		char name[64];
		std::snprintf(name, sizeof(name), "WindowOverViewport_%08X", static_cast<unsigned>(viewport->ID));
		constexpr auto flags = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
							   ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
							   ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
							   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
							   ImGuiWindowFlags_NoScrollWithMouse;
		ImGui::Begin(name, nullptr, flags);
		const auto id = ImGui::GetID("DockSpace");
		if (reset || !ImGui::DockBuilderGetNode(id))
		{
			ImGui::DockBuilderRemoveNode(id);
			ImGui::DockBuilderAddNode(id, ImGuiDockNodeFlags_DockSpace);
			ImGui::DockBuilderSetNodePos(id, position);
			ImGui::DockBuilderSetNodeSize(id, size);
			auto center = id;
			const auto bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.25f, nullptr, &center);
			const auto left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.22f, nullptr, &center);
			const auto right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.36f, nullptr, &center);
			ImGui::DockBuilderDockWindow("Hierarchy", left);
			ImGui::DockBuilderDockWindow("Inspector", right);
			ImGui::DockBuilderDockWindow("Viewport", center);
			ImGui::DockBuilderDockWindow("Assets", bottom);
			ImGui::DockBuilderDockWindow("Diagnostics", bottom);
			ImGui::DockBuilderDockWindow("Project", bottom);
			ImGui::DockBuilderFinish(id);
		}
		ImGui::DockSpace(id);
		ImGui::End();
		ImGui::PopStyleVar(3);
		return id;
	}
}
