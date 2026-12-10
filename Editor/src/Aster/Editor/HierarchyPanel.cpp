#include "Aster/Editor/HierarchyPanel.h"
#include <imgui_internal.h>
#include <stdexcept>
#include <string_view>

namespace Aster
{
	HierarchyDrawResult DrawHierarchy(const EditorSceneSnapshotData& snapshot, std::string& selection)
	{
		const auto* context = ImGui::GetCurrentContext();
		if (!context || !context->WithinFrameScope || !context->CurrentWindow)
			throw std::logic_error("Hierarchy requires an active ImGui window/frame");
		const auto& document = snapshot.Document;
		if (!document.is_object() || !document.contains("entities") || !document.at("entities").is_array() ||
			document.at("entities").size() > SceneSerializer::MaxEntities)
			throw std::invalid_argument("Hierarchy requires a bounded scene snapshot");
		const auto& entities = document.at("entities");
		HierarchyDrawResult result;
		ImGuiListClipper clipper;
		clipper.Begin(static_cast<int>(entities.size()), ImGui::GetTextLineHeightWithSpacing());
		while (clipper.Step())
			for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
			{
				const auto& entity = entities[static_cast<size_t>(index)];
				const auto& id = entity.at("id").get_ref<const std::string&>();
				const auto& components = entity.at("components");
				const std::string_view name =
					components.contains("Tag")
						? std::string_view(components.at("Tag").at("name").get_ref<const std::string&>())
						: "Untagged";
				const auto position = ImGui::GetCursorScreenPos();
				ImGui::PushID(id.c_str());
				const bool clicked = ImGui::Selectable("##entity", selection == id, 0, {0, ImGui::GetTextLineHeight()});
				// Names are literal text, not ImGui label/ID syntax. UUID scopes keep
				// identical names and names containing ##/### independently selectable.
				if (ImGui::IsItemVisible())
					ImGui::GetWindowDrawList()->AddText(position, ImGui::GetColorU32(ImGuiCol_Text), name.data(),
														name.data() + name.size());
				ImGui::PopID();
				if (clicked && selection != id)
				{
					selection = id;
					result.SelectionChanged = true;
				}
				++result.SubmittedRows;
			}
		return result;
	}
}
