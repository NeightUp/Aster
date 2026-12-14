#pragma once

#include "Aster/Editor/GizmoOperation.h"
#include <array>
#include <cstddef>
#include <glm/glm.hpp>
#include <optional>

namespace Aster
{
	struct ViewportGuides
	{
		bool Grid = false, Origin = true, Orientation = true;
	};
	struct ViewportToolRequests
	{
		std::optional<GizmoOperation> Operation;
		std::optional<glm::vec2> EditorOrientation;
		std::optional<bool> SceneCamera;
		bool FrameAll = false, Reload = false;
	};
	class ViewportTools
	{
	public:
		// Owner-thread UI only; draw inside the viewport window. Shortcuts require
		// its keyboard focus, stopped editing, no text field, popup, gesture or capture.
		ViewportToolRequests Draw(GizmoOperation operation, bool sceneCamera, bool editing, bool gesture,
								  bool captured);
		const ViewportGuides& GetGuides() const
		{
			return m_Guides;
		}

	private:
		ViewportGuides m_Guides;
	};
	// Clip to Vulkan's homogeneous [-w,w] XY / [0,w] Z volume before dividing.
	// Returned screen endpoints are finite and bounded by the supplied rectangle.
	std::optional<std::array<glm::vec2, 2>> ProjectGuideSegment(const glm::mat4& viewProjection, glm::vec3 start,
																glm::vec3 end, glm::vec2 position, glm::vec2 size);
	struct ViewportGuideResult
	{
		size_t GridSegments = 0;
		bool OriginVisible = false, OrientationDrawn = false;
	};
	// Noninteractive foreground guides, clipped to the image. Grid is an optional
	// ground-plane overlay (not depth occluded). Disabled for game/authored cameras.
	ViewportGuideResult DrawViewportGuides(const glm::mat4& view, const glm::mat4& projection, glm::vec3 focus,
										   float distance, glm::vec2 position, glm::vec2 size,
										   const ViewportGuides& guides, bool editorView);
}
