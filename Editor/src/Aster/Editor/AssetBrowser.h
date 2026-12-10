#pragma once
#include "Aster/Editor/ProjectAssets.h"
#include <filesystem>
#include <optional>

namespace Aster
{
	// Editor-thread UI. Owns only a refreshable filesystem snapshot and selection;
	// does not retain scene references or perform project/document mutations.
	class AssetBrowser
	{
	public:
		// Draw the toolbar button in the caller's window and the optional Assets window.
		// Returns an owned prefab path request for the owner to apply transactionally.
		std::optional<std::string> Draw(const ProjectDocument& project, bool allowInstantiation = false);

	private:
		void Refresh(const ProjectDocument& project, std::string_view directory);
		bool m_Open = false;
		std::filesystem::path m_Project;
		ProjectAssetListing m_Listing;
		std::string m_Selected, m_Error;
	};
}
