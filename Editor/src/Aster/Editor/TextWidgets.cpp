#include "Aster/Editor/TextWidgets.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <imgui_internal.h>
#include <limits>
#include <stdexcept>

namespace ImStb
{
#include <imstb_textedit.h>
}

// This small editor adapter uses the pinned ImGui text undo engine. Revisit its
// key values and state layout whenever the dependency is upgraded.
static_assert(IMGUI_VERSION_NUM == 19312);

namespace Aster
{
	namespace
	{
		bool HasFrame()
		{
			const auto* context = ImGui::GetCurrentContext();
			return context && context->WithinFrameScope && context->CurrentWindow;
		}
		void ValidateFlags(ImGuiInputTextFlags flags)
		{
			if (flags & (ImGuiInputTextFlags_CallbackAlways | ImGuiInputTextFlags_CallbackResize |
						 ImGuiInputTextFlags_CallbackCharFilter | ImGuiInputTextFlags_CallbackEdit |
						 ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackHistory))
				throw std::invalid_argument("Text widget owns its editing callback");
		}
		void PropertyLabel(const char* label)
		{
			auto& context = *ImGui::GetCurrentContext();
			const auto next = context.NextItemData;
			ImGui::TextWrapped("%.*s", static_cast<int>(ImGui::FindRenderedTextEnd(label) - label), label);
			// Label submission must not consume metadata intended for the input,
			// notably InputNumber's NoMarkEdited flag and a caller's width.
			context.NextItemData = next;
		}
	}
	int TextWidgets::Callback(ImGuiInputTextCallbackData* data)
	{
		auto& self = *static_cast<TextWidgets*>(data->UserData);
		if (self.m_Owner != data->ID || self.m_Action != Action::Paste)
			return 0;
		self.m_Action = Action::None;
		const int begin = std::min(data->SelectionStart, data->SelectionEnd);
		const int end = std::max(data->SelectionStart, data->SelectionEnd);
		if (self.m_Paste.size() < static_cast<size_t>(data->BufSize - data->BufTextLen + end - begin))
		{
			data->DeleteChars(begin, end - begin);
			data->InsertChars(begin, self.m_Paste.c_str());
		}
		self.m_Paste.clear();
		return 0;
	}

	bool TextWidgets::ShouldStack(const char* label, int count) const
	{
		if (!m_ResponsiveLabels || ImGui::FindRenderedTextEnd(label) == label)
			return false;
		const float width = ImGui::CalcItemWidth();
		const float minimum = ImGui::CalcTextSize("-0.000").x + ImGui::GetStyle().FramePadding.x * 2;
		return width < minimum * static_cast<float>(count) +
						   ImGui::GetStyle().ItemInnerSpacing.x * static_cast<float>(count - 1) ||
			   width + ImGui::CalcTextSize(label, ImGui::FindRenderedTextEnd(label)).x +
					   ImGui::GetStyle().ItemInnerSpacing.x >
				   ImGui::GetContentRegionAvail().x;
	}

	bool TextWidgets::InputText(const char* label, char* buffer, size_t capacity, ImGuiInputTextFlags flags)
	{
		if (!HasFrame() || !label || !buffer || capacity == 0 ||
			capacity > static_cast<size_t>(std::numeric_limits<int>::max()) || !std::memchr(buffer, 0, capacity))
			throw std::invalid_argument("Text widget requires a context and a nonempty buffer");
		ValidateFlags(flags);
		auto& context = *ImGui::GetCurrentContext();
		auto* window = ImGui::GetCurrentWindow();
		if (window->SkipItems)
			return false;
		const auto id = window->GetID(label);
		ImGui::PushID(label);
		const auto popupID = ImGui::GetID("Text editing");
		ImGui::PopID();
		if (ImGui::IsPopupOpen(popupID, ImGuiPopupFlags_None) &&
			ImGui::IsKeyPressed(ImGuiKey_Escape, ImGuiInputFlags_None, ImGuiKeyOwner_Any))
		{
			ImGui::SetKeyOwner(ImGuiKey_Escape, popupID);
			ImGui::ClosePopupToLevel(context.BeginPopupStack.Size, true);
			m_Action = Action::None;
			m_Paste.clear();
		}
		const bool disabled = (context.CurrentItemFlags & ImGuiItemFlags_Disabled) != 0;
		const bool readOnly = disabled || (flags & ImGuiInputTextFlags_ReadOnly);
		if (m_Owner == id && readOnly)
		{
			m_Action = Action::None;
			m_Paste.clear();
			if (disabled)
				m_Open = false;
		}
		auto* state = ImGui::GetInputTextState(id);
		if (m_Owner == id && m_Open)
			ImGui::SetKeyboardFocusHere();
		if (m_Owner == id && state && !readOnly)
		{
			if (m_Action == Action::Undo)
				state->OnKeyPressed(0x20000A);
			else if (m_Action == Action::Delete || m_Action == Action::Cut)
				state->OnKeyPressed(0x200008);
			if (m_Action != Action::Paste)
				m_Action = Action::None;
		}
		const bool stacked = ShouldStack(label);
		if (stacked)
		{
			PropertyLabel(label);
			ImGui::SetNextItemWidth(std::max(1.0f, ImGui::GetContentRegionAvail().x));
			// Hashing an empty label with the existing ID as seed gives that exact
			// ID. Text state, undo and context-menu ownership survive reflow.
			ImGui::PushOverrideID(id);
		}
		const bool changed = ImGui::InputText(stacked ? "" : label, buffer, capacity,
											  flags | ImGuiInputTextFlags_CallbackAlways, Callback, this);
		if (stacked)
			ImGui::PopID();
		const auto item = context.LastItemData;
		state = ImGui::GetInputTextState(id);
		ImGui::PushID(label);
		if (!disabled && ImGui::IsItemClicked(ImGuiMouseButton_Right))
		{
			m_Owner = id;
			m_Open = true;
			m_Action = Action::None;
		}
		// Wait until the field has acquired its native state before opening.
		if (m_Owner == id && m_Open && state && context.ActiveId == id)
		{
			ImGui::OpenPopup("Text editing");
			m_Open = false;
		}
		if (ImGui::BeginPopup("Text editing", ImGuiWindowFlags_NoNavFocus))
		{
			const bool selected = state && state->HasSelection();
			const bool secret = (flags & ImGuiInputTextFlags_Password) != 0;
			const int length = !readOnly && state ? state->TextLen : static_cast<int>(std::strlen(buffer));
			const char* text = !readOnly && state ? state->TextA.Data : buffer;
			const auto choose = [&](const char* title, const char* shortcut, Action action, bool enabled)
			{
				if (ImGui::MenuItem(title, shortcut, false, enabled))
					m_Action = action;
			};
			const bool macKeys = ImGui::GetIO().ConfigMacOSXBehaviors;
			choose("Undo", macKeys ? "Cmd+Z" : "Ctrl+Z", Action::Undo,
				   !readOnly && state && !(flags & ImGuiInputTextFlags_NoUndoRedo) &&
					   state->Stb->undostate.undo_point > 0);
			ImGui::Separator();
			choose("Cut", macKeys ? "Cmd+X" : "Ctrl+X", Action::Cut, !readOnly && !secret && selected);
			choose("Copy", macKeys ? "Cmd+C" : "Ctrl+C", Action::Copy, !secret && selected);
			// Bound clipboard scanning and keep a filtered single-line UTF-8 draft.
			const char* clipboard = ImGui::GetClipboardText();
			std::string paste;
			bool valid = clipboard != nullptr;
			if (clipboard)
			{
				const char* p = clipboard;
				for (; *p && p - clipboard < 1024 * 1024;)
				{
					unsigned int c = 0;
					const int bytes = ImTextCharFromUtf8(&c, p, nullptr);
					const bool replacement = bytes == 3 && std::memcmp(p, "\xEF\xBF\xBD", 3) == 0;
					if (bytes <= 0 || (c == IM_UNICODE_CODEPOINT_INVALID && !replacement))
					{
						valid = false;
						break;
					}
					bool accepted = c >= 32 && c != 127;
					if ((flags & ImGuiInputTextFlags_CharsNoBlank) && ImCharIsBlankW(c))
						accepted = false;
					if ((flags & ImGuiInputTextFlags_CharsDecimal) &&
						!((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == '*' || c == '/'))
						accepted = false;
					if ((flags & ImGuiInputTextFlags_CharsScientific) &&
						!((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == '*' || c == '/' ||
						  c == 'e' || c == 'E'))
						accepted = false;
					if ((flags & ImGuiInputTextFlags_CharsHexadecimal) &&
						!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
						accepted = false;
					if (accepted)
					{
						if ((flags & ImGuiInputTextFlags_CharsUppercase) && c >= 'a' && c <= 'z')
							paste.push_back(static_cast<char>(c - 'a' + 'A'));
						else
							paste.append(p, static_cast<size_t>(bytes));
					}
					p += bytes;
				}
				if (*p)
					valid = false;
			}
			const int selectedBytes = selected ? std::abs(state->GetSelectionEnd() - state->GetSelectionStart()) : 0;
			valid = valid && !paste.empty() && paste.size() <= 1024 * 1024 && length >= selectedBytes &&
					static_cast<size_t>(length - selectedBytes) < capacity &&
					paste.size() < capacity - static_cast<size_t>(length - selectedBytes);
			choose("Paste", macKeys ? "Cmd+V" : "Ctrl+V", Action::Paste, !readOnly && valid);
			if (!readOnly && !valid && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
				ImGui::SetTooltip(paste.empty() ? "The clipboard has no text suitable for this field."
												: "The clipboard text is invalid or too long for this field.");
			choose("Delete", "Del", Action::Delete, !readOnly && selected);
			ImGui::Separator();
			choose("Select All", macKeys ? "Cmd+A" : "Ctrl+A", Action::SelectAll, state && length > 0);
			if ((m_Action == Action::Cut || m_Action == Action::Copy) && selected)
			{
				const int begin = std::min(state->GetSelectionStart(), state->GetSelectionEnd());
				const int end = std::max(state->GetSelectionStart(), state->GetSelectionEnd());
				ImGui::SetClipboardText(std::string(text + begin, text + end).c_str());
			}
			if (m_Action == Action::Paste)
				m_Paste = std::move(paste);
			if (m_Action == Action::SelectAll)
				state->SelectAll();
			if (m_Action == Action::Copy || m_Action == Action::SelectAll)
				m_Action = Action::None;
			ImGui::EndPopup();
			// Menu buttons temporarily take ActiveId. Restore the same text owner
			// without reinitializing its selection or native undo history.
			ImGui::SetActiveID(id, window);
			context.ActiveIdIsJustActivated = false;
		}
		ImGui::PopID();
		context.LastItemData = item;
		return changed;
	}

	bool TextWidgets::InputFloat(const char* label, float* value, const char* format, ImGuiInputTextFlags flags)
	{
		return InputNumber(label, ImGuiDataType_Float, value, format, flags | ImGuiInputTextFlags_CharsScientific);
	}

	bool TextWidgets::InputUnsigned(const char* label, uint32_t* value)
	{
		return InputNumber(label, ImGuiDataType_U32, value, "%u", ImGuiInputTextFlags_CharsDecimal);
	}

	bool TextWidgets::InputNumber(const char* label, ImGuiDataType type, void* value, const char* format,
								  ImGuiInputTextFlags flags)
	{
		if (!HasFrame() || !label || !value || !format)
			throw std::invalid_argument("Numeric text widget requires a context, value and format");
		ValidateFlags(flags);
		auto& context = *ImGui::GetCurrentContext();
		if (ImGui::GetCurrentWindow()->SkipItems)
			return false;
		char buffer[64];
		ImGui::DataTypeFormatString(buffer, IM_COUNTOF(buffer), type, value, format);
		context.NextItemData.ItemFlagsSet |= ImGuiItemFlags_NoMarkEdited;
		const bool entered = InputText(label, buffer, sizeof(buffer), flags | ImGuiInputTextFlags_AutoSelectAll);
		const auto& item = context.LastItemData;
		const bool apply = (item.ItemFlags & ImGuiItemFlags_LiveEditOnInputScalar)
							   ? (item.StatusFlags & ImGuiItemStatusFlags_EditedInternal) != 0
							   : context.DeactivatedItemData.ID == item.ID;
		const bool changed = apply && !(flags & ImGuiInputTextFlags_ReadOnly) &&
							 !(item.ItemFlags & ImGuiItemFlags_Disabled) &&
							 ImGui::DataTypeApplyFromText(buffer, type, value, format);
		context.LastItemData.ItemFlags &= ~ImGuiItemFlags_NoMarkEdited;
		if (changed)
			ImGui::MarkItemEdited(item.ID);
		return (flags & ImGuiInputTextFlags_EnterReturnsTrue) ? entered : changed;
	}

	bool TextWidgets::InputFloats(const char* label, float* values, int count, const char* format,
								  ImGuiInputTextFlags flags)
	{
		if (!HasFrame() || !label || !values || !format)
			throw std::invalid_argument("Numeric text widget requires a context and values");
		ValidateFlags(flags);
		if (ImGui::GetCurrentWindow()->SkipItems)
			return false;
		bool changed = false;
		const bool stacked = ShouldStack(label, count);
		const float available = std::max(1.0f, ImGui::GetContentRegionAvail().x);
		const float gap = ImGui::GetStyle().ItemInnerSpacing.x;
		const float minimum = ImGui::CalcTextSize("-0.000").x + ImGui::GetStyle().FramePadding.x * 2;
		const int columns =
			stacked ? std::clamp(static_cast<int>((available + gap) / (minimum + gap)), 1, count) : count;
		ImGui::BeginGroup();
		if (stacked)
			PropertyLabel(label);
		ImGui::PushID(label);
		if (!stacked)
			ImGui::PushMultiItemsWidths(count, ImGui::CalcItemWidth());
		for (int index = 0; index < count; ++index)
		{
			ImGui::PushID(index);
			if (index % columns > 0)
				ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
			if (stacked)
				ImGui::PushItemWidth((available - gap * static_cast<float>(columns - 1)) / static_cast<float>(columns));
			changed |= InputFloat("", values + index, format, flags);
			ImGui::PopID();
			ImGui::PopItemWidth();
		}
		ImGui::PopID();
		const char* end = ImGui::FindRenderedTextEnd(label);
		if (!stacked && end != label)
		{
			ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
			ImGui::TextUnformatted(label, end);
		}
		ImGui::EndGroup();
		return changed;
	}

	bool TextWidgets::InputFloat3(const char* label, float* values, const char* format, ImGuiInputTextFlags flags)
	{
		return InputFloats(label, values, 3, format, flags);
	}

	bool TextWidgets::InputFloat4(const char* label, float* values, const char* format, ImGuiInputTextFlags flags)
	{
		return InputFloats(label, values, 4, format, flags);
	}
}
