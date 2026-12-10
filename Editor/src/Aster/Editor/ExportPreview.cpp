#include "Aster/Editor/ExportPreview.h"
#include "Aster/Core/Path.h"
#include <cstring>
#include <imgui.h>

namespace Aster
{
	void ExportPreview::Draw(const ProjectDocument& project)
	{
		const auto revision = project.GetDocument().GetRevision().ToString();
		if (m_Project != project.GetProjectFile())
		{
			m_Project = project.GetProjectFile();
			m_Recipe.fill(0);
			auto recipe = m_Project.filename();
			recipe.replace_extension(".asterexport");
			const auto text = PathToUTF8(recipe);
			if (text.size() < m_Recipe.size())
				std::memcpy(m_Recipe.data(), text.data(), text.size());
			m_Plan.reset();
			m_Error.clear();
		}
		if (m_Revision != revision)
		{
			m_Revision = revision;
			m_Plan.reset();
			m_Error.clear();
		}
		ImGui::BeginDisabled(!project.IsOpen());
		if (ImGui::Button("Export preview"))
			ImGui::OpenPopup("Preview game export");
		ImGui::EndDisabled();
		if (ImGui::BeginPopupModal("Preview game export", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::TextUnformatted("Validate the saved project and the files selected for packaging.");
			ImGui::TextUnformatted("Relative recipe paths start at the project directory.");
			ImGui::SetNextItemWidth(480);
			if (ImGui::InputText("Recipe", m_Recipe.data(), m_Recipe.size()))
			{
				m_Plan.reset();
				m_Error.clear();
			}
			ImGui::BeginDisabled(project.IsModified() || project.GetDocument().IsTransactionActive());
			if (ImGui::Button("Validate package"))
			{
				m_Plan.reset();
				m_Error.clear();
				try
				{
					m_Plan = BuildExportPlanFromFile(project, PathFromUTF8(m_Recipe.data()));
				}
				catch (const std::exception& error)
				{
					m_Error = error.what();
				}
			}
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::Button("Close"))
				ImGui::CloseCurrentPopup();
			if (project.IsModified())
				ImGui::TextUnformatted("Save scene changes before validating.");
			if (!m_Error.empty())
				ImGui::TextWrapped("%s", m_Error.c_str());
			if (m_Plan)
			{
				ImGui::Text("Game: %s", m_Plan->Name.c_str());
				ImGui::Text("Start scene: %s", m_Plan->StartScene.c_str());
				ImGui::Text("%zu files | %zu scene documents | %llu content bytes", m_Plan->Files.size(),
							m_Plan->Scenes.size(), static_cast<unsigned long long>(m_Plan->PayloadBytes));
				if (ImGui::BeginChild("Export files", {540, 180}, ImGuiChildFlags_Borders))
				{
					ImGuiListClipper clipper;
					clipper.Begin(static_cast<int>(m_Plan->Files.size()));
					while (clipper.Step())
						for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
							ImGui::TextUnformatted(m_Plan->Files[static_cast<size_t>(index)].c_str());
				}
				ImGui::EndChild();
				ImGui::TextUnformatted("Preview only; no archive was written. Revalidate after external file changes.");
			}
			ImGui::EndPopup();
		}
	}
}
