#pragma once
#include <imgui.h>

namespace Aster
{
	// Call once per frame before drawing editor panels. The dockspace occupies
	// the viewport work area minus pixel insets reserved for toolbar/status.
	// Existing docking IDs remain stable; reset creates a five-panel workspace.
	ImGuiID DrawEditorWorkspace(bool reset = false, float topInset = 0, float bottomInset = 0);
}
