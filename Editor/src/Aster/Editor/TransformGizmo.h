#pragma once
#include "Aster/Editor/SceneDocument.h"
#include "Aster/Editor/SceneViewport.h"

namespace Aster
{
	// One translation gesture owns one document transaction. Rotation and signed
	// scale stay untouched; inspector fields author them without decomposition.
	class TransformGizmo
	{
	public:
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
		std::string m_EntityID;
		bool m_Drawn = false;
		bool m_Hovered = false;
		bool m_WaitForRelease = false;
	};
}
