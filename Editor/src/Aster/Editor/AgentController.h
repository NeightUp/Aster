#pragma once
#include "Aster/Editor/ProjectDocument.h"
#include "Aster/Input/InputState.h"
#include <cstdint>
#include <functional>
#include <glm/vec2.hpp>
#include <stdexcept>

namespace Aster
{
	class ExportJob;
	struct AgentActions
	{
		std::function<void()> FrameViewport;
		std::function<void()> ReloadAssets;
		std::function<void()> CloseEditor = {};
		std::function<bool()> IsPlaying = {};
		std::function<std::string(std::string_view)> PlayAction = {};
		// Owner-thread viewport state: status/editor/scene. Returns an owned JSON
		// object; changing the view does not edit the authoring document.
		std::function<std::string(std::string_view)> ViewportCameraAction = {};
		// Owner-thread GPU readback/encoding of the last completed viewport frame.
		std::function<std::string(uint32_t)> CaptureViewport = {};
		// One paused gameplay tick from owned input values, never desktop events.
		std::function<std::string(const InputState&)> StepPlayInput = {};
		// Explicit device opt-in for agent starts; false always requests offline.
		std::function<std::string(bool)> StartPlayWithAudio = {};
		// Owner-thread orbit/pan pixel deltas and zoom wheel units. Uses the same
		// navigation as the GUI, without injecting desktop input or editing scenes.
		std::function<std::string(glm::vec2, glm::vec2, float)> NavigateViewport = {};
	};

	// Main-thread command dispatcher. Transports must marshal requests onto the
	// editor thread. Each mutation requires the current document revision token.
	class AgentController
	{
	public:
		// Optional export service must outlive this controller; all dispatch stays
		// on the editor thread. Workers never receive the project or selection.
		AgentController(ProjectDocument& project, std::string& selection, AgentActions actions = {},
						ExportJob* exportJob = nullptr)
			: m_Project(project), m_Selection(selection), m_Actions(std::move(actions)), m_ExportJob(exportJob)
		{
			if (static_cast<bool>(m_Actions.IsPlaying) != static_cast<bool>(m_Actions.PlayAction))
				throw std::invalid_argument("Play action and busy-state callbacks must be supplied together");
			if (m_Actions.StepPlayInput && !m_Actions.PlayAction)
				throw std::invalid_argument("Input steps require the play status adapter");
			if (m_Actions.StartPlayWithAudio && !m_Actions.PlayAction)
				throw std::invalid_argument("Audio play starts require the play status adapter");
		}
		std::string Execute(std::string_view request);

	private:
		ProjectDocument& m_Project;
		std::string& m_Selection;
		AgentActions m_Actions;
		ExportJob* m_ExportJob = nullptr;
	};
}
