#include "Aster/Editor/InspectorSections.h"
#include <algorithm>
#include <array>
#include <imgui_internal.h>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace Aster
{
	namespace
	{
		void CheckFrame()
		{
			if (!ImGui::GetCurrentContext() || !ImGui::GetCurrentContext()->WithinFrameScope)
				throw std::logic_error("Inspector requires an active ImGui frame");
		}
		constexpr std::array Types{"Tag",		  "Transform",		  "Camera",			"MeshRenderer",
								   "Environment", "DirectionalLight", "RenderSettings", "RigidBody",
								   "Script",	  "AudioSource"};
		constexpr std::array Labels{"Tag",
									"Transform",
									"Camera",
									"Mesh renderer",
									"Environment lighting",
									"Directional light",
									"Scene rendering",
									"Physics (body and collider)",
									"Lua script",
									"Audio source"};
	}
	void InspectorSections::Request(std::string_view entity, std::string_view component,
									const nlohmann::json& components)
	{
		if (entity.empty() || !components.is_object() ||
			std::find(Types.begin(), Types.end(), component) == Types.end() || components.contains(component))
			throw std::invalid_argument("Invalid Add Component request");
		m_Entity = entity;
		m_Draft = component;
	}
	bool InspectorSections::IsDraft(std::string_view component) const
	{
		return m_Draft == component;
	}
	void InspectorSections::DrawAddMenu(std::string_view entity, const nlohmann::json& components)
	{
		CheckFrame();
		if (m_Entity != entity || (!m_Draft.empty() && components.contains(m_Draft)))
		{
			m_Entity = entity;
			m_Draft.clear();
		}
		if (ImGui::Button("Add Component..."))
			ImGui::OpenPopup("AddComponent");
		if (ImGui::BeginPopup("AddComponent"))
		{
			for (size_t index = 0; index < Types.size(); ++index)
				if (!components.contains(Types[index]) && ImGui::MenuItem(Labels[index]))
					Request(entity, Types[index], components);
			ImGui::EndPopup();
		}
		if (!m_Draft.empty())
		{
			ImGui::TextWrapped("New component draft: fill its fields below, then apply.");
			if (ImGui::SmallButton("Cancel component draft"))
				m_Draft.clear();
		}
		ImGui::Spacing();
	}
	bool InspectorSections::Begin(const char* component, const char* label, bool attached)
	{
		CheckFrame();
		if (!attached && !IsDraft(component))
			return false;
		return ImGui::CollapsingHeader(label, ImGuiTreeNodeFlags_DefaultOpen);
	}
}
