#pragma once
#include "Aster/Editor/ExportPlan.h"
#include "Aster/Editor/TextWidgets.h"
#include <array>
#include <optional>

namespace Aster
{
	class ExportJob;
	// Main-thread UI over the shared planner and export job. Cached previews are
	// discarded when the recipe input, project or document revision changes.
	class ExportPreview
	{
	public:
		void Draw(const ProjectDocument& project, ExportJob* job, bool busy, std::string_view unavailable,
				  bool requestOpen = false);

	private:
		TextWidgets m_TextWidgets;
		std::array<char, 4097> m_Recipe{};
		std::array<char, 4097> m_Output{};
#ifdef __APPLE__
		std::array<char, 256> m_BundleIdentifier{};
		std::array<char, 11> m_BundleVersion{};
#endif
		std::filesystem::path m_Project;
		std::string m_Revision, m_Error;
		std::optional<ExportPlan> m_Plan;
	};
}
