#pragma once
#include <cstdint>
#include <imgui.h>
#include <string>

namespace Aster
{
	// One instance per editor UI owner. Main thread only; the ImGui context must
	// outlive every call. Inputs require an active ImGui window/frame. No borrowed
	// caller buffer is retained between frames.
	class TextWidgets
	{
	public:
		TextWidgets() = default;
		TextWidgets(const TextWidgets&) = delete;
		TextWidgets& operator=(const TextWidgets&) = delete;
		// Opt-in property layout: keep labels/fields readable in narrow, scaled
		// inspectors. Layout changes retain native text IDs and editing history.
		void SetResponsiveLabels(bool enabled)
		{
			m_ResponsiveLabels = enabled;
		}
		bool InputText(const char* label, char* buffer, size_t capacity, ImGuiInputTextFlags flags = 0);
		bool InputFloat(const char* label, float* value, const char* format = "%.3f", ImGuiInputTextFlags flags = 0);
		bool InputUnsigned(const char* label, uint32_t* value);
		bool InputFloat3(const char* label, float* values, const char* format = "%.3f", ImGuiInputTextFlags flags = 0);
		bool InputFloat4(const char* label, float* values, const char* format = "%.3f", ImGuiInputTextFlags flags = 0);

	private:
		enum class Action
		{
			None,
			Undo,
			Cut,
			Copy,
			Paste,
			Delete,
			SelectAll
		};
		static int Callback(ImGuiInputTextCallbackData* data);
		bool InputNumber(const char* label, ImGuiDataType type, void* value, const char* format,
						 ImGuiInputTextFlags flags);
		bool InputFloats(const char* label, float* values, int count, const char* format, ImGuiInputTextFlags flags);
		bool ShouldStack(const char* label, int count = 1) const;
		bool m_ResponsiveLabels = false;
		ImGuiID m_Owner = 0;
		Action m_Action = Action::None;
		std::string m_Paste;
		bool m_Open = false;
	};
}
