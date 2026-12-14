#pragma once

#include <span>

namespace Aster
{
	struct EditorIcon
	{
		int Size;
		std::span<const unsigned char> Pixels;
	};
	// Immutable process-lifetime RGBA data generated from the same mark as the ICO.
	EditorIcon GetEditorIcon();
	// Draw inside an active ImGui window/frame. Zero uses the current frame height.
	void DrawEditorWordmark(float height = 0);
}
