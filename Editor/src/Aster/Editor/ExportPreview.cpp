#include "Aster/Editor/ExportPreview.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/ExportJob.h"
#include <algorithm>
#include <cstring>
#include <imgui.h>

namespace Aster
{
	void ExportPreview::Draw(const ProjectDocument& project, ExportJob* job, bool busy, std::string_view unavailable,
							 bool requestOpen)
	{
		const auto jobStatus = job ? job->GetStatus() : ExportJobStatus{};
		const bool running = jobStatus.State == ExportJobState::Running;
		const auto revision = project.GetDocument().GetRevision().ToString();
		if (m_Project != project.GetProjectFile())
		{
			m_Project = project.GetProjectFile();
			m_Recipe.fill(0);
			m_Output.fill(0);
#ifdef __APPLE__
			m_BundleIdentifier.fill(0);
			m_BundleVersion.fill(0);
#endif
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
		if (ImGui::Button("Export game") || (requestOpen && project.IsOpen()))
			ImGui::OpenPopup("Game export");
		ImGui::EndDisabled();
		const auto area = ImGui::GetMainViewport()->WorkSize;
		ImGui::SetNextWindowSizeConstraints({560, 0}, {std::max(560.0f, area.x - 24), std::max(180.0f, area.y - 24)});
		if (ImGui::BeginPopupModal("Game export", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::BeginDisabled(busy || running);
			ImGui::TextUnformatted("Validate the saved project and the files selected for packaging.");
			ImGui::TextUnformatted("Relative recipe paths start at the project directory.");
			ImGui::SetNextItemWidth(480);
			if (m_TextWidgets.InputText("Recipe", m_Recipe.data(), m_Recipe.size()))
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
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::Button("Close"))
				ImGui::CloseCurrentPopup();
			if (project.IsModified())
				ImGui::TextUnformatted("Save scene changes before validating.");
			if (!m_Error.empty())
				ImGui::TextWrapped("%s", m_Error.c_str());
			ImGui::BeginDisabled(busy || running);
			ImGui::SetNextItemWidth(480);
			if (m_TextWidgets.InputText("Output ZIP", m_Output.data(), m_Output.size()))
				m_Error.clear();
#ifdef __APPLE__
			ImGui::TextUnformatted("Application metadata (optional; blank uses defaults)");
			ImGui::SetNextItemWidth(480);
			if (m_TextWidgets.InputText("Bundle identifier", m_BundleIdentifier.data(), m_BundleIdentifier.size()))
				m_Error.clear();
			ImGui::SetNextItemWidth(160);
			if (m_TextWidgets.InputText("Bundle version", m_BundleVersion.data(), m_BundleVersion.size()))
				m_Error.clear();
#endif
			ImGui::BeginDisabled(!job || !m_Output[0] || project.IsModified());
			if (ImGui::Button("Export ZIP"))
			{
				m_Error.clear();
				try
				{
					ExportOptions options;
#ifdef __APPLE__
					if (m_BundleIdentifier[0])
						options.BundleIdentifier = m_BundleIdentifier.data();
					if (m_BundleVersion[0])
						options.BundleVersion = m_BundleVersion.data();
#endif
					job->Start(project, PathFromUTF8(m_Recipe.data()), PathFromUTF8(m_Output.data()), options);
				}
				catch (const std::exception& error)
				{
					m_Error = error.what();
				}
			}
			ImGui::EndDisabled();
			ImGui::EndDisabled();
			if (!job)
				ImGui::TextWrapped("Export tools unavailable: %.*s", static_cast<int>(unavailable.size()),
								   unavailable.data());
			ImGui::TextWrapped("Output paths start at the project directory; choose a new ZIP in an existing folder.");
			if (running)
			{
				if (ImGui::Button("Cancel export"))
					job->Cancel(jobStatus.ID);
			}
			if (jobStatus.State != ExportJobState::Idle)
			{
				ImGui::TextWrapped("%s", jobStatus.Message.c_str());
				ImGui::TextWrapped("%s", PathToUTF8(jobStatus.Output).c_str());
			}
			if (m_Plan)
			{
				ImGui::Text("Game: %s", m_Plan->Name.c_str());
				ImGui::Text("Start scene: %s", m_Plan->StartScene.c_str());
				ImGui::Text("%zu files | %zu scene documents | %llu content bytes", m_Plan->Files.size(),
							m_Plan->Scenes.size(), static_cast<unsigned long long>(m_Plan->PayloadBytes));
				if (ImGui::BeginChild("Export files", {0, 180}, ImGuiChildFlags_Borders))
				{
					ImGuiListClipper clipper;
					clipper.Begin(static_cast<int>(m_Plan->Files.size()));
					while (clipper.Step())
						for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
							ImGui::TextUnformatted(m_Plan->Files[static_cast<size_t>(index)].c_str());
				}
				ImGui::EndChild();
				ImGui::TextUnformatted("Preview is not a file snapshot. Keep source files stable during export.");
			}
			ImGui::EndPopup();
		}
	}
}
