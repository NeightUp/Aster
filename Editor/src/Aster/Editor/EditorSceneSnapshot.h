#pragma once
#include "Aster/Editor/PlaySession.h"
#include <nlohmann/json.hpp>
#include <optional>

namespace Aster
{
	struct EditorSceneSnapshotData
	{
		std::string Text;
		nlohmann::json Document;
	};

	// Owner-thread visible-scene cache shared by hierarchy/inspector/viewport.
	// Owns text/JSON only, never scene pointers or component references. Returned
	// references expire on a refresh with a changed key, move or destruction.
	class EditorSceneSnapshot
	{
	public:
		const EditorSceneSnapshotData& Refresh(const SceneDocument& document, const PlaySession& play);

	private:
		struct Key
		{
			UUID DocumentRevision, PlayRevision;
			uint64_t Ticks;
			bool Playing;
			bool operator==(const Key&) const = default;
		};
		std::optional<Key> m_Key;
		EditorSceneSnapshotData m_Data;
	};
}
