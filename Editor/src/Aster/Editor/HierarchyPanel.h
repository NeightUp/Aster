#pragma once
#include "Aster/Editor/EditorSceneSnapshot.h"
#include <cstddef>
#include <string>

namespace Aster
{
	struct HierarchyDrawResult
	{
		bool SelectionChanged = false;
		size_t SubmittedRows = 0;
	};

	// Draw inside the owner's active ImGui window/frame. Requires an owned,
	// validated EditorSceneSnapshot. Selection uses UUIDs and may be offscreen;
	// the scene/history are never changed. No snapshot references are retained.
	// SubmittedRows measures UI work for diagnostics without counting clipped rows.
	HierarchyDrawResult DrawHierarchy(const EditorSceneSnapshotData& snapshot, std::string& selection);
}
