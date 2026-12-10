#include "Aster/Runtime/RuntimeLayout.h"
#include "Aster/Assets/AssetPath.h"
#include <stdexcept>

namespace Aster
{
	RuntimeLayout ResolveRuntimeLayout(const std::filesystem::path& executable)
	{
		if (!executable.is_absolute())
			throw std::invalid_argument("Runtime executable path must be absolute");
		const auto file = std::filesystem::canonical(executable);
		if (!std::filesystem::is_regular_file(file))
			throw std::invalid_argument("Runtime executable must be a regular file");
		const auto binaryRoot = file.parent_path();
		const auto contents = binaryRoot.parent_path();
		if (binaryRoot.filename() != "MacOS" || contents.filename() != "Contents" ||
			contents.parent_path().extension() != ".app")
			return {binaryRoot, binaryRoot, false};
		(void)ResolveAssetPath(contents, "Info.plist");
		auto directory = [&](const char* name)
		{
			const auto resolved = std::filesystem::canonical(contents / name);
			const auto relative = resolved.lexically_relative(contents);
			if (!std::filesystem::is_directory(resolved) || resolved == contents || relative.empty() ||
				relative.is_absolute() || *relative.begin() == "..")
				throw std::invalid_argument("Application directory must remain beneath Contents");
			return resolved;
		};
		return {directory("Resources"), directory("Frameworks"), true};
	}
}
