#pragma once
#include "Aster/Assets/AssetPath.h"
#include <string>

namespace Aster
{
	class Scene;
	inline constexpr size_t MaxScriptInstances = 256;
	void ValidateSceneScripts(const Scene& scene);
	struct ScriptComponent
	{
		std::string Asset;
		void Validate() const
		{
			ValidateAssetPath(Asset);
		}
	};
}
