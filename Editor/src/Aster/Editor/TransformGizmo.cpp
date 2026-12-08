#include "Aster/Editor/TransformGizmo.h"
#include "Aster/Scene/TransformComponent.h"
#include <ImGuizmo.h>
#include <glm/gtc/type_ptr.hpp>
#include <nlohmann/json.hpp>

namespace Aster
{
	void TransformGizmo::Cancel(SceneDocument& document)
	{
		if (IsActive() && document.IsTransactionActive())
			document.CancelTransaction();
		m_EntityID.clear();
		m_Hovered = false;
		m_WaitForRelease = ImGui::IsMouseDown(ImGuiMouseButton_Left);
		ImGuizmo::Enable(false);
	}

	void TransformGizmo::BeginFrame(SceneDocument& document)
	{
		ImGuizmo::BeginFrame();
		m_Drawn = false;
		m_Hovered = false;
		if (IsActive() && !document.IsTransactionActive())
			Cancel(document);
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
			m_WaitForRelease = false;
		if (IsActive() && ImGui::IsKeyPressed(ImGuiKey_Escape))
			Cancel(document);
	}

	void TransformGizmo::Draw(SceneDocument& document, std::string_view selection, const SceneViewport& viewport,
							  ImVec2 position, ImVec2 size)
	{
		m_Drawn = true;
		if (selection.empty() || m_WaitForRelease)
			return;
		if (IsActive() && selection != m_EntityID)
		{
			Cancel(document);
			return;
		}
		const auto& scene = document.GetScene();
		const auto selected = scene.FindEntity(UUID::Parse(selection));
		if (!scene.HasComponent<TransformComponent>(selected))
			return;
		glm::mat4 world(1);
		world[3] = glm::vec4(scene.GetComponent<TransformComponent>(selected).Position, 1);
		const auto view = viewport.GetView();
		auto projection = viewport.GetProjection();
		// ImGuizmo expects +Y-up clip coordinates and performs its own screen flip.
		for (int column = 0; column < 4; ++column)
			projection[column][1] *= -1;
		ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
		ImGuizmo::SetRect(position.x, position.y, size.x, size.y);
		ImGuizmo::SetOrthographic(false);
		ImGuizmo::Enable(true);
		const bool changed = ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(projection), ImGuizmo::TRANSLATE,
												  ImGuizmo::WORLD, glm::value_ptr(world));
		m_Hovered = ImGuizmo::IsOver(ImGuizmo::TRANSLATE);
		if (ImGuizmo::IsUsing() && !IsActive())
		{
			m_EntityID = selection;
			try
			{
				document.BeginTransaction();
			}
			catch (...)
			{
				m_EntityID.clear();
				throw;
			}
		}
		if (changed && IsActive())
		{
			const auto entities = scene.GetEntities();
			for (size_t index = 0; index < entities.size(); ++index)
				if (entities[index] == selected)
				{
					using Json = nlohmann::json;
					const auto patch =
						Json::array({{{"op", "replace"},
									  {"path", "/entities/" + std::to_string(index) + "/components/Transform/position"},
									  {"value", {world[3].x, world[3].y, world[3].z}}}});
					document.Apply(Json{{"format", "aster.commands"}, {"version", 1}, {"patch", patch}}.dump());
					break;
				}
		}
	}

	void TransformGizmo::EndFrame(SceneDocument& document)
	{
		if (!IsActive())
			return;
		if (!m_Drawn)
		{
			Cancel(document);
			return;
		}
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
		{
			document.CommitTransaction();
			m_EntityID.clear();
		}
	}
}
