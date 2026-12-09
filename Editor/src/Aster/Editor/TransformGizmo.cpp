#include "Aster/Editor/TransformGizmo.h"
#include "Aster/Scene/TransformComponent.h"
#include <ImGuizmo.h>
#include <glm/gtc/type_ptr.hpp>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace Aster
{
	void TransformGizmo::SetOperation(GizmoOperation operation)
	{
		if (operation != GizmoOperation::Translate && operation != GizmoOperation::Rotate &&
			operation != GizmoOperation::Scale)
			throw std::invalid_argument("Unknown gizmo operation");
		if (IsActive())
			throw std::logic_error("Cannot change gizmo operation during a gesture");
		m_Operation = operation;
	}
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
		const auto transform = scene.GetComponent<TransformComponent>(selected);
		glm::mat4 world = m_Operation == GizmoOperation::Translate ? glm::mat4(1)
																   : glm::mat4_cast(glm::normalize(transform.Rotation));
		world[3] = glm::vec4(transform.Position, 1);
		const auto operation = m_Operation == GizmoOperation::Translate ? ImGuizmo::TRANSLATE
							   : m_Operation == GizmoOperation::Rotate	? ImGuizmo::ROTATE
																		: ImGuizmo::SCALE;
		const auto view = viewport.GetView();
		auto projection = viewport.GetProjection();
		// ImGuizmo expects +Y-up clip coordinates and performs its own screen flip.
		for (int column = 0; column < 4; ++column)
			projection[column][1] *= -1;
		ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
		ImGuizmo::SetRect(position.x, position.y, size.x, size.y);
		ImGuizmo::SetOrthographic(false);
		ImGuizmo::Enable(true);
		const bool changed = ImGuizmo::Manipulate(
			glm::value_ptr(view), glm::value_ptr(projection), operation,
			m_Operation == GizmoOperation::Scale ? ImGuizmo::LOCAL : ImGuizmo::WORLD, glm::value_ptr(world));
		m_Hovered = ImGuizmo::IsOver(operation);
		if (ImGuizmo::IsUsing() && !IsActive())
		{
			m_EntityID = selection;
			m_InitialScale = transform.Scale;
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
					std::string field = "position";
					Json value = {world[3].x, world[3].y, world[3].z};
					if (m_Operation == GizmoOperation::Rotate)
					{
						const auto rotation = glm::normalize(glm::quat_cast(glm::mat3(world)));
						field = "rotation";
						value = {rotation.w, rotation.x, rotation.y, rotation.z};
					}
					else if (m_Operation == GizmoOperation::Scale)
					{
						field = "scale";
						value = {m_InitialScale.x * glm::length(glm::vec3(world[0])),
								 m_InitialScale.y * glm::length(glm::vec3(world[1])),
								 m_InitialScale.z * glm::length(glm::vec3(world[2]))};
					}
					const auto patch =
						Json::array({{{"op", "replace"},
									  {"path", "/entities/" + std::to_string(index) + "/components/Transform/" + field},
									  {"value", value}}});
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
