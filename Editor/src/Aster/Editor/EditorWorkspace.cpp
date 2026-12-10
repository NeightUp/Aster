#include "Aster/Editor/EditorWorkspace.h"
#include <cstdio>
#include <imgui_internal.h>

namespace Aster
{
	ImGuiID DrawEditorWorkspace(bool reset)
	{
		const auto* viewport = ImGui::GetMainViewport();
		const ImVec2 position{viewport->WorkPos.x, viewport->WorkPos.y + viewport->WorkSize.y * 0.25f};
		const ImVec2 size{viewport->WorkSize.x, viewport->WorkSize.y * 0.55f};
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
			const auto left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.25f, nullptr, &center);
			const auto right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.4f, nullptr, &center);
			ImGui::DockBuilderDockWindow("Hierarchy", left);
			ImGui::DockBuilderDockWindow("Inspector", right);
			ImGui::DockBuilderDockWindow("Viewport", center);
			ImGui::DockBuilderFinish(id);
		}
		ImGui::DockSpace(id);
		ImGui::End();
		ImGui::PopStyleVar(3);
		return id;
	}
}
