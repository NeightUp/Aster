#pragma once

namespace Aster
{
	struct EditorAppearance
	{
		float Scale = 1.0f;
		bool Hierarchy = true, Inspector = true, Viewport = true, Assets = true, Diagnostics = true, Project = false;
		bool operator==(const EditorAppearance&) const = default;
	};
	void ValidateEditorAppearance(const EditorAppearance& appearance);
	// Apply outside an ImGui frame. Rebuilds the base style, so repeated scale
	// changes cannot accumulate rounding or multiply previous dimensions.
	void ApplyEditorAppearance(const EditorAppearance& appearance);
}
