#include "Aster/Editor/AssetBrowser.h"
#include "Aster/Editor/ProjectDocument.h"
#include <algorithm>
#include <imgui.h>
#include <optional>

namespace Aster
{
	void AssetBrowser::Refresh(const ProjectDocument& project, std::string_view directory)
	{
		try
		{
			auto listing = ListProjectAssets(project, directory);
			m_Listing = std::move(listing);
			m_Selected.clear();
			m_Error.clear();
		}
		catch (const std::exception& error)
		{
			m_Listing = {};
			m_Selected.clear();
			m_Error = error.what();
		}
	}
	std::optional<std::string> AssetBrowser::Draw(const ProjectDocument& project, bool& open, bool allowInstantiation)
	{
		std::optional<std::string> instantiate;
		const bool changed = m_Project != project.GetProjectFile();
		if (changed)
		{
			m_Project = project.GetProjectFile();
			m_Listing = {};
			m_Selected.clear();
			m_Error.clear();
		}
		if (open && (changed || !m_WasOpen) && project.IsOpen())
			Refresh(project, {});
		m_WasOpen = open;
		if (!open)
			return {};
		ImGui::SetNextWindowSize({600, 400}, ImGuiCond_FirstUseEver);
		const auto* viewport = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(
			{viewport->WorkPos.x + viewport->WorkSize.x * 0.2f, viewport->WorkPos.y + viewport->WorkSize.y * 0.3f},
			ImGuiCond_FirstUseEver);
		if (ImGui::Begin("Assets", &open))
		{
			if (!project.IsOpen())
				ImGui::TextUnformatted("Open a project to browse its files.");
			else
			{
				if (ImGui::Button("Refresh"))
					Refresh(project, m_Listing.Directory);
				ImGui::SameLine();
				ImGui::BeginDisabled(m_Listing.Directory.empty());
				if (ImGui::Button("Up"))
				{
					const auto slash = m_Listing.Directory.rfind('/');
					const auto parent =
						slash == std::string::npos ? std::string{} : m_Listing.Directory.substr(0, slash);
					Refresh(project, parent);
				}
				ImGui::EndDisabled();
				ImGui::SameLine();
				ImGui::TextUnformatted(m_Listing.Directory.empty() ? "Project root" : m_Listing.Directory.c_str());
				if (!m_Error.empty())
					ImGui::TextWrapped("%s", m_Error.c_str());
				if (m_Listing.Skipped)
					ImGui::TextWrapped("Skipped %zu symlinks, special files or nonportable paths.", m_Listing.Skipped);
				std::optional<std::string> navigate;
				const float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetTextLineHeightWithSpacing();
				const float height =
					std::max(2 * ImGui::GetTextLineHeightWithSpacing(), ImGui::GetContentRegionAvail().y - footer);
				if (ImGui::BeginChild("Files", {0, height}, ImGuiChildFlags_Borders))
				{
					for (size_t index = 0; index < m_Listing.Entries.size(); ++index)
					{
						const auto& entry = m_Listing.Entries[index];
						ImGui::PushID(static_cast<int>(index));
						const auto slash = entry.Path.rfind('/');
						const auto name = entry.Path.substr(slash == std::string::npos ? 0 : slash + 1);
						const auto label = (entry.Directory ? "[Folder] " : "") + name;
						// Separate IDs from filename text: portable names may contain ##.
						const auto position = ImGui::GetCursorScreenPos();
						if (ImGui::Selectable("##entry", m_Selected == entry.Path))
						{
							if (entry.Directory)
								navigate = entry.Path;
							else
								m_Selected = entry.Path;
						}
						if (!entry.Directory && ImGui::IsItemHovered())
							ImGui::SetTooltip("%ju bytes", entry.Bytes);
						ImGui::GetWindowDrawList()->AddText(position, ImGui::GetColorU32(ImGuiCol_Text), label.c_str());
						ImGui::PopID();
					}
				}
				ImGui::EndChild();
				if (navigate)
					Refresh(project, *navigate);
				ImGui::Text("%s", m_Selected.empty() ? "Select a file to copy its project-relative path."
													 : m_Selected.c_str());
				if (!m_Selected.empty() && ImGui::IsItemHovered())
					ImGui::SetTooltip("%s", m_Selected.c_str());
				ImGui::BeginDisabled(m_Selected.empty());
				if (ImGui::Button("Copy path"))
					ImGui::SetClipboardText(m_Selected.c_str());
				ImGui::EndDisabled();
				ImGui::SameLine();
				ImGui::BeginDisabled(!allowInstantiation ||
									 !(m_Selected.ends_with(".json") || m_Selected.ends_with(".prefab")));
				if (ImGui::Button("Instantiate prefab"))
					instantiate = m_Selected;
				ImGui::EndDisabled();
			}
		}
		ImGui::End();
		m_WasOpen = open;
		return instantiate;
	}
}
