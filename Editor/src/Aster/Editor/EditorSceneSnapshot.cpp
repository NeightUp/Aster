#include "Aster/Editor/EditorSceneSnapshot.h"
#include <type_traits>

namespace Aster
{
	const EditorSceneSnapshotData& EditorSceneSnapshot::Refresh(const SceneDocument& document, const PlaySession& play)
	{
		const auto* scene = play.GetScene();
		const Key key{document.GetRevision(), scene ? play.GetRevision() : UUID{}, scene ? play.GetTickCount() : 0,
					  scene != nullptr};
		if (m_Key && *m_Key == key)
			return m_Data;
		// Running ticks do not change the play-control revision. Faults can mutate
		// a clone before its tick counter advances, so both identities are needed.
		auto text = scene ? SceneSerializer::Serialize(*scene) : document.Save();
		auto parsed = nlohmann::json::parse(text);
		static_assert(std::is_nothrow_move_assignable_v<EditorSceneSnapshotData>);
		m_Data = {std::move(text), std::move(parsed)};
		m_Key = key;
		return m_Data;
	}
}
