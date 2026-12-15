#include "Aster/Input/InputState.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Aster
{
	namespace
	{
		constexpr std::array<std::string_view, static_cast<size_t>(Key::Count)> s_KeyNames{
			"A",	   "B",		   "C",			"D",		  "E",			 "F",
			"G",	   "H",		   "I",			"J",		  "K",			 "L",
			"M",	   "N",		   "O",			"P",		  "Q",			 "R",
			"S",	   "T",		   "U",			"V",		  "W",			 "X",
			"Y",	   "Z",		   "0",			"1",		  "2",			 "3",
			"4",	   "5",		   "6",			"7",		  "8",			 "9",
			"Space",   "Enter",	   "Escape",	"Tab",		  "Backspace",	 "Delete",
			"Left",	   "Right",	   "Up",		"Down",		  "Home",		 "End",
			"PageUp",  "PageDown", "LeftShift", "RightShift", "LeftControl", "RightControl",
			"LeftAlt", "RightAlt", "LeftSuper", "RightSuper", "F1",			 "F2",
			"F3",	   "F4",	   "F5",		"F6",		  "F7",			 "F8",
			"F9",	   "F10",	   "F11",		"F12"};
		constexpr std::array<std::string_view, 8> s_MouseNames{"Left",	  "Right",	 "Middle",	"Button4",
															   "Button5", "Button6", "Button7", "Button8"};
		template <typename Enum>
		size_t Index(Enum value, size_t count)
		{
			auto index = static_cast<size_t>(value);
			if (index >= count)
				throw std::invalid_argument("Unknown input key or button");
			return index;
		}
	}
	Key ParseKey(std::string_view name)
	{
		auto found = std::find(s_KeyNames.begin(), s_KeyNames.end(), name);
		if (found == s_KeyNames.end())
			throw std::invalid_argument("Unknown input key name");
		return static_cast<Key>(found - s_KeyNames.begin());
	}
	MouseButton ParseMouseButton(std::string_view name)
	{
		auto found = std::find(s_MouseNames.begin(), s_MouseNames.end(), name);
		if (found == s_MouseNames.end())
			throw std::invalid_argument("Unknown mouse button name");
		return static_cast<MouseButton>(found - s_MouseNames.begin());
	}
	std::string_view GetKeyName(Key key)
	{
		return s_KeyNames[Index(key, s_KeyNames.size())];
	}
	std::string_view GetMouseButtonName(MouseButton button)
	{
		return s_MouseNames[Index(button, s_MouseNames.size())];
	}
	void InputState::SetKey(Key key, bool down)
	{
		auto& state = m_Keys[Index(key, m_Keys.size())];
		if (down && !m_Focused)
			return;
		if (state.Down != down)
		{
			(down ? state.Pressed : state.Released) = true;
			state.Down = down;
		}
	}
	void InputState::SetMouseButton(MouseButton button, bool down)
	{
		auto& state = m_Mouse[Index(button, m_Mouse.size())];
		if (down && !m_Focused)
			return;
		if (state.Down != down)
		{
			if (down && !state.Pressed)
				state.PressCursor = m_Cursor;
			(down ? state.Pressed : state.Released) = true;
			state.Down = down;
		}
	}
	void InputState::SetCursorPosition(glm::dvec2 position)
	{
		if (!std::isfinite(position.x) || !std::isfinite(position.y) || std::abs(position.x) > 1e9 ||
			std::abs(position.y) > 1e9)
			throw std::invalid_argument("Cursor coordinates must be finite and within +/-1e9");
		m_Cursor = position;
	}
	void InputState::AddScroll(glm::dvec2 offset)
	{
		if (!std::isfinite(offset.x) || !std::isfinite(offset.y))
			throw std::invalid_argument("Scroll offsets must be finite");
		if (!m_Focused)
			return;
		m_Scroll = glm::clamp(m_Scroll + glm::clamp(offset, glm::dvec2(-10000), glm::dvec2(10000)), glm::dvec2(-10000),
							  glm::dvec2(10000));
	}
	void InputState::SetFocused(bool focused)
	{
		m_Focused = focused;
		if (!focused)
		{
			auto release = [](auto& states)
			{
				for (auto& state : states)
				{
					state.Released = state.Released || state.Down;
					state.Down = state.Pressed = false;
				}
			};
			release(m_Keys);
			release(m_Mouse);
			m_Scroll = glm::dvec2(0);
		}
	}
	void InputState::SetViewport(const InputViewport& viewport)
	{
		for (int i = 0; i < 2; ++i)
			if (!std::isfinite(viewport.Origin[i]) || std::abs(viewport.Origin[i]) > 1e9 ||
				!std::isfinite(viewport.Size[i]) || viewport.Size[i] <= 0 || viewport.Size[i] > 1e9)
				throw std::invalid_argument("Viewport requires finite origin and positive logical size within 1e9");
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
				if (!std::isfinite(viewport.ViewProjection[column][row]))
					throw std::invalid_argument("Viewport projection must be finite");
		const glm::dmat4 matrix(viewport.ViewProjection);
		const auto determinant = glm::determinant(matrix);
		if (!std::isfinite(determinant) || determinant == 0)
			throw std::invalid_argument("Viewport projection must be invertible");
		const auto inverse = glm::inverse(matrix);
		for (int column = 0; column < 4; ++column)
			for (int row = 0; row < 4; ++row)
				if (!std::isfinite(inverse[column][row]))
					throw std::invalid_argument("Viewport inverse projection must be finite");
		m_Viewport = viewport;
		m_InverseViewProjection = inverse;
	}
	void InputState::ClearViewport()
	{
		m_Viewport.reset();
	}
	std::optional<glm::dvec2> InputState::GetViewportSize() const
	{
		return m_Viewport ? std::optional(m_Viewport->Size) : std::nullopt;
	}
	std::optional<CursorRay> InputState::GetCursorRay() const
	{
		return RayAt(m_Cursor);
	}
	std::optional<CursorRay> InputState::GetMousePressRay(MouseButton button) const
	{
		const auto& state = m_Mouse[Index(button, m_Mouse.size())];
		return state.Pressed ? RayAt(state.PressCursor) : std::nullopt;
	}
	std::optional<CursorRay> InputState::RayAt(glm::dvec2 position) const
	{
		if (!m_Focused || !m_Viewport || !m_Viewport->PointerEnabled)
			return std::nullopt;
		const auto uv = (position - m_Viewport->Origin) / m_Viewport->Size;
		if (uv.x < 0 || uv.y < 0 || uv.x >= 1 || uv.y >= 1)
			return std::nullopt;
		// Public camera projection already flips Y: top-left maps to NDC (-1,-1).
		auto nearPoint = m_InverseViewProjection * glm::dvec4(uv * 2.0 - 1.0, 0, 1);
		auto farPoint = m_InverseViewProjection * glm::dvec4(uv * 2.0 - 1.0, 1, 1);
		if (nearPoint.w == 0 || farPoint.w == 0)
			return std::nullopt;
		const auto origin = glm::dvec3(nearPoint) / nearPoint.w;
		const auto delta = glm::dvec3(farPoint) / farPoint.w - origin;
		const auto length = glm::length(delta);
		if (!std::isfinite(length) || length == 0)
			return std::nullopt;
		return CursorRay{origin, delta / length};
	}
	void InputState::EndTick()
	{
		for (auto& state : m_Keys)
			state.Pressed = state.Released = false;
		for (auto& state : m_Mouse)
			state.Pressed = state.Released = false;
		m_Scroll = glm::dvec2(0);
	}
	bool InputState::IsKeyDown(Key key) const
	{
		return m_Keys[Index(key, m_Keys.size())].Down;
	}
	bool InputState::WasKeyPressed(Key key) const
	{
		return m_Keys[Index(key, m_Keys.size())].Pressed;
	}
	bool InputState::WasKeyReleased(Key key) const
	{
		return m_Keys[Index(key, m_Keys.size())].Released;
	}
	bool InputState::IsMouseDown(MouseButton button) const
	{
		return m_Mouse[Index(button, m_Mouse.size())].Down;
	}
	bool InputState::WasMousePressed(MouseButton button) const
	{
		return m_Mouse[Index(button, m_Mouse.size())].Pressed;
	}
	bool InputState::WasMouseReleased(MouseButton button) const
	{
		return m_Mouse[Index(button, m_Mouse.size())].Released;
	}
}
