#pragma once
#include <array>
#include <glm/glm.hpp>
#include <optional>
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
	struct InputViewport
	{
		glm::dvec2 Origin{0}, Size{0}; // Logical window pixels; excludes any presentation bars.
		glm::mat4 ViewProjection{1};   // The camera used for this displayed image (Vulkan Z in [0,1]).
		bool PointerEnabled = true;	   // Host occlusion/modal gate; layout dimensions remain available.
	};
	struct CursorRay
	{
		glm::dvec3 Origin{0}, Direction{0}; // Near-plane origin, normalized world-space direction.
	};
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
		// Host-owned snapshot, independent of scene lifetime. Invalid mappings leave the old one intact.
		void SetViewport(const InputViewport& viewport);
		void ClearViewport();
		std::optional<glm::dvec2> GetViewportSize() const;
		// Position of the first press edge this tick; other absence rules match GetCursorRay.
		std::optional<CursorRay> GetMousePressRay(MouseButton button) const;
		// No ray when unfocused, unmapped, occluded or outside the half-open rectangle.
		std::optional<CursorRay> GetCursorRay() const;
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
			glm::dvec2 PressCursor{0};
		};
		std::array<ButtonState, static_cast<size_t>(Key::Count)> m_Keys{};
		std::array<ButtonState, static_cast<size_t>(MouseButton::Count)> m_Mouse{};
		glm::dvec2 m_Cursor{0}, m_Scroll{0};
		std::optional<CursorRay> RayAt(glm::dvec2 position) const;
		std::optional<InputViewport> m_Viewport;
		glm::dmat4 m_InverseViewProjection{1};
		bool m_Focused = true;
	};
}
