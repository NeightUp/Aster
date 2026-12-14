#pragma once
#include "Aster/Editor/EditorAppearance.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace Aster
{
	struct EditorChromeState
	{
		std::string ProjectName, DeviceName, Status, Playback = "Stopped";
		std::span<const std::filesystem::path> Recents;
		size_t Entities = 0;
		uint64_t PlayTicks = 0;
		bool Modified = false, CanEdit = false, CanSave = false, CanUndo = false, CanRedo = false;
		bool CanPlay = false, CanPause = false, CanResume = false, CanStep = false, CanStop = false;
		bool GameplayCaptured = false;
	};
	struct EditorRequests
	{
		bool NewProject = false, OpenProject = false, Save = false, Export = false, Close = false;
		bool Undo = false, Redo = false, AddEntity = false, ResetWorkspace = false, Welcome = false,
			 ProjectTools = false;
		std::optional<std::filesystem::path> Recent;
		std::string_view Playback;
	};
	// Pure owner-thread UI: reads snapshots and produces owned requests. It never
	// reads/writes scenes or retains the state/recents span after a Draw call.
	class EditorChrome
	{
	public:
		void DrawMenus(const EditorChromeState& state, EditorAppearance& appearance, EditorRequests& requests);
		void DrawToolbar(const EditorChromeState& state, EditorRequests& requests);
		void DrawStatus(const EditorChromeState& state);
		static float GetToolbarHeight();
		static float GetStatusHeight();
		// A newly exposed dock host needs one settled frame before modal focus.
		static bool IsModalHostReady();

	private:
		bool m_About = false, m_Shortcuts = false;
	};
}
