#pragma once
#include <filesystem>
#include <string>

namespace Aster
{
	struct GamePackage
	{
		std::string Name;
		std::filesystem::path AssetRoot, SceneFile;
	};
	// Reads bounded AsterGame.json metadata; assets live in Content underneath
	// the package root. No editor code or scene mutation is involved.
	GamePackage LoadGamePackage(const std::filesystem::path& root);
}
