#pragma once
#include "Aster/Editor/ExportPlan.h"
#include <array>
#include <optional>

namespace Aster
{
	// Main-thread UI over the shared read-only export planner. Cached results are
	// discarded when the recipe input, project or document revision changes.
	class ExportPreview
	{
	public:
		void Draw(const ProjectDocument& project);

	private:
		std::array<char, 4097> m_Recipe{};
		std::filesystem::path m_Project;
		std::string m_Revision, m_Error;
		std::optional<ExportPlan> m_Plan;
	};
}
