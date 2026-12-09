#include "Aster/Scripting/ScriptComponent.h"
#include "Aster/Scene/Scene.h"

namespace Aster
{
	void ValidateSceneScripts(const Scene& scene)
	{
		size_t count = 0;
		for (auto entity : scene.GetEntities())
			if (scene.HasComponent<ScriptComponent>(entity))
			{
				scene.GetComponent<ScriptComponent>(entity).Validate();
				if (++count > MaxScriptInstances)
					throw std::invalid_argument("Scene exceeds 256 script instances");
			}
	}
}
