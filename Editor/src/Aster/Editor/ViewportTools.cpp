#include "Aster/Editor/ViewportTools.h"
#include <imgui_internal.h>
#include <stdexcept>

namespace Aster
{
	ViewportToolRequests ViewportTools::Draw(GizmoOperation operation, bool sceneCamera, bool editing, bool gesture,
											 bool captured)
	{
		if (!ImGui::GetCurrentContext() || !ImGui::GetCurrentContext()->WithinFrameScope)
			throw std::logic_error("Viewport tools require an active ImGui frame");
		if (operation != GizmoOperation::Translate && operation != GizmoOperation::Rotate &&
			operation != GizmoOperation::Scale)
			throw std::invalid_argument("Unknown viewport transform operation");
		ViewportToolRequests requests;
		const bool shortcut = editing && !gesture && !captured && !ImGui::GetIO().WantTextInput &&
							  ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
							  !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
		bool first = true;
		auto place = [&](const char* label)
		{
			const float width = ImGui::CalcTextSize(label).x + ImGui::GetStyle().FramePadding.x * 2;
			const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
			if (!first && ImGui::GetItemRectMax().x + width + ImGui::GetStyle().ItemSpacing.x <= right)
				ImGui::SameLine();
			first = false;
		};
		ImGui::BeginDisabled(!editing || gesture || captured);
		constexpr std::array labels{"Move (W)", "Rotate (E)", "Scale (R)"};
		constexpr std::array keys{ImGuiKey_W, ImGuiKey_E, ImGuiKey_R};
		for (size_t index = 0; index < labels.size(); ++index)
		{
			place(labels[index]);
			const auto selected = static_cast<GizmoOperation>(index);
			if (operation == selected)
				ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_Header));
			if (ImGui::Button(labels[index]) || (shortcut && ImGui::Shortcut(keys[index])))
				requests.Operation = selected;
			if (operation == selected)
				ImGui::PopStyleColor();
		}
		ImGui::EndDisabled();
		place("Frame All (F)");
		ImGui::BeginDisabled(gesture || captured);
		if (ImGui::Button("Frame All (F)") || (shortcut && ImGui::Shortcut(ImGuiKey_F)))
			requests.FrameAll = true;
		place("View...");
		if (ImGui::Button("View..."))
			ImGui::OpenPopup("ViewportView");
		if (ImGui::BeginPopup("ViewportView"))
		{
			if (ImGui::Checkbox("Scene camera preview", &sceneCamera))
				requests.SceneCamera = sceneCamera;
			if (ImGui::MenuItem("Perspective overview"))
				requests.EditorOrientation = glm::vec2(0.65f, 0.5f);
			if (ImGui::MenuItem("Front view"))
				requests.EditorOrientation = glm::vec2(0);
			ImGui::Separator();
			ImGui::TextDisabled("Authoring guides (editor view)");
			ImGui::Checkbox("Ground grid", &m_Guides.Grid);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("Y = 0 guide drawn above scene geometry. Editor view only.");
			ImGui::Checkbox("World origin", &m_Guides.Origin);
			ImGui::Checkbox("Camera orientation", &m_Guides.Orientation);
			ImGui::Separator();
			if (ImGui::MenuItem("Reload assets"))
				requests.Reload = true;
			ImGui::EndPopup();
		}
		ImGui::EndDisabled();
		return requests;
	}
}
