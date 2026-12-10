#pragma once
#include <imgui.h>

namespace Aster
{
	// Call once per frame before drawing editor panels. The dockspace occupies
	// only the area between the fixed Scene and Diagnostics bars. A missing tree
	// or explicit reset creates the default three-panel arrangement.
	ImGuiID DrawEditorWorkspace(bool reset = false);
}
