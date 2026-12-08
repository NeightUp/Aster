#pragma once
#include "Aster/Editor/ProjectDocument.h"
#include <functional>

namespace Aster
{
	struct AgentActions
	{
		std::function<void()> FrameViewport;
		std::function<void()> ReloadAssets;
		std::function<void()> CloseEditor = {};
	};

	// Main-thread command dispatcher. Transports must marshal requests onto the
	// editor thread. Each mutation requires the current document revision token.
	class AgentController
	{
	public:
		AgentController(ProjectDocument& project, std::string& selection, AgentActions actions = {})
			: m_Project(project), m_Selection(selection), m_Actions(std::move(actions))
		{
		}
		std::string Execute(std::string_view request);

	private:
		ProjectDocument& m_Project;
		std::string& m_Selection;
		AgentActions m_Actions;
	};
}
