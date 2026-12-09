#pragma once
#include "Aster/Editor/SceneDocument.h"
#include "Aster/Editor/SceneViewport.h"

namespace Aster
{
	enum class GizmoOperation
	{
		Translate,
		Rotate,
		Scale
	};
	// One gesture owns one document transaction. Signed scale is kept separate
	// from the rigid gizmo matrix, avoiding ambiguous mirrored decomposition.
	class TransformGizmo
	{
	public:
		void SetOperation(GizmoOperation operation);
		GizmoOperation GetOperation() const
		{
			return m_Operation;
		}
		void BeginFrame(SceneDocument& document);
		void Draw(SceneDocument& document, std::string_view selection, const SceneViewport& viewport, ImVec2 position,
				  ImVec2 size);
		void EndFrame(SceneDocument& document);
		void Cancel(SceneDocument& document);
		bool IsActive() const
		{
			return !m_EntityID.empty();
		}
		bool IsHovered() const
		{
			return m_Hovered;
		}

	private:
		GizmoOperation m_Operation = GizmoOperation::Translate;
		glm::vec3 m_InitialScale{1};
		std::string m_EntityID;
		bool m_Drawn = false;
		bool m_Hovered = false;
		bool m_WaitForRelease = false;
	};
}
