#pragma once
#include <filesystem>

namespace Aster
{
	struct RuntimeLayout
	{
		std::filesystem::path PackageRoot, NativeLibraryRoot;
		bool ApplicationBundle = false;
	};
	// Inspect the physical executable location, independent of CWD. Standard
	// .app/Contents/MacOS executables use confined sibling Resources/Frameworks;
	// other executables retain the flat layout. Owned paths are a filesystem
	// snapshot, not a lock against concurrent external writers. No code is loaded.
	RuntimeLayout ResolveRuntimeLayout(const std::filesystem::path& executable);
}
