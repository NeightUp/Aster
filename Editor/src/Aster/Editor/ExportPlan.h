#pragma once
#include "Aster/Editor/ProjectDocument.h"
#include <cstdint>

namespace Aster
{
	struct ExportPlan
	{
		std::string Name, StartScene;
		std::vector<std::string> Files, Scenes;
		uint64_t PayloadBytes = 0;
	};
	// Read-only planning through the shared project/document validation model.
	// Requires a saved, open project. Recipes explicitly list assets and additional
	// scene/prefab documents; dynamic Lua dependencies cannot be inferred.
	ExportPlan BuildExportPlan(const ProjectDocument& project, std::string_view recipe);
	// Reads a bounded recipe file without changing project state. Relative paths
	// are resolved under the open project's root, independent of process CWD.
	ExportPlan BuildExportPlanFromFile(const ProjectDocument& project, const std::filesystem::path& recipe);
}
