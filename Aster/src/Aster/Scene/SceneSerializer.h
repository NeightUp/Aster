#pragma once

#include "Aster/Scene/Scene.h"

#include <memory>
#include <string>
#include <string_view>

namespace Aster
{

	class SceneSerializer
	{
	public:
		static constexpr size_t MaxDocumentBytes = 16 * 1024 * 1024;
		static constexpr size_t MaxEntities = 100000;
		static std::string Serialize(const Scene& scene);
		// Builds an isolated scene; callers replace their active scene only on success.
		static std::unique_ptr<Scene> Deserialize(std::string_view document);
	};

}
