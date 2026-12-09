#pragma once
#include <array>
#include <glm/glm.hpp>
#include <string_view>

namespace Aster
{
	enum class Key
	{
		A,
		B,
		C,
		D,
		E,
		F,
		G,
		H,
		I,
		J,
		K,
		L,
		M,
		N,
		O,
		P,
		Q,
		R,
		S,
		T,
		U,
		V,
		W,
		X,
		Y,
		Z,
		D0,
		D1,
		D2,
		D3,
		D4,
		D5,
		D6,
		D7,
		D8,
		D9,
		Space,
		Enter,
		Escape,
		Tab,
		Backspace,
		Delete,
		Left,
		Right,
		Up,
		Down,
		Home,
		End,
		PageUp,
		PageDown,
		LeftShift,
		RightShift,
		LeftControl,
		RightControl,
		LeftAlt,
		RightAlt,
		LeftSuper,
		RightSuper,
		F1,
		F2,
		F3,
		F4,
		F5,
		F6,
		F7,
		F8,
		F9,
		F10,
		F11,
		F12,
		Count
	};
	enum class MouseButton
	{
		Left,
		Right,
		Middle,
		Button4,
		Button5,
		Button6,
		Button7,
		Button8,
		Count
	};
	Key ParseKey(std::string_view name);
	MouseButton ParseMouseButton(std::string_view name);
	std::string_view GetKeyName(Key key);
	std::string_view GetMouseButtonName(MouseButton button);
	// Single-threaded event accumulator. Edges survive render frames without a
	// simulation tick, and EndTick consumes them once for all script instances.
	class InputState
	{
	public:
		void SetKey(Key key, bool down);
		void SetMouseButton(MouseButton button, bool down);
		void SetCursorPosition(glm::dvec2 position);
		void AddScroll(glm::dvec2 offset);
		void SetFocused(bool focused);
		void EndTick();
		bool IsKeyDown(Key key) const;
		bool WasKeyPressed(Key key) const;
		bool WasKeyReleased(Key key) const;
		bool IsMouseDown(MouseButton button) const;
		bool WasMousePressed(MouseButton button) const;
		bool WasMouseReleased(MouseButton button) const;
		glm::dvec2 GetCursorPosition() const
		{
			return m_Cursor;
		}
		glm::dvec2 GetScroll() const
		{
			return m_Scroll;
		}
		bool IsFocused() const
		{
			return m_Focused;
		}

	private:
		struct ButtonState
		{
			bool Down = false, Pressed = false, Released = false;
		};
		std::array<ButtonState, static_cast<size_t>(Key::Count)> m_Keys{};
		std::array<ButtonState, static_cast<size_t>(MouseButton::Count)> m_Mouse{};
		glm::dvec2 m_Cursor{0}, m_Scroll{0};
		bool m_Focused = true;
	};
}
