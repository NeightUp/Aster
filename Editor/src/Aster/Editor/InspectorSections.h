#pragma once

#include <nlohmann/json_fwd.hpp>
#include <string>
#include <string_view>

namespace Aster
{

	// Owner-thread UI state only. Owns no scene/component references or mutations.
	class InspectorSections
	{
	public:
		// Draw inside an active window with the selected entity UUID pushed as an ID.
		// The caller commits drafts through SceneDocument; success clears them on refresh.
		void DrawAddMenu(std::string_view entity, const nlohmann::json& components);
		bool Begin(const char* component, const char* label, bool attached);
		// Selects an owned draft without modifying the document. Invalid types reject.
		void Request(std::string_view entity, std::string_view component, const nlohmann::json& components);
		bool IsDraft(std::string_view component) const;

	private:
		std::string m_Entity;
		std::string m_Draft;
	};

}
