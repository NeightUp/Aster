#pragma once
#include "Aster/Input/InputState.h"

namespace Aster
{
	// Editor-thread input ownership. Hover does not revoke a capture. The caller
	// tests outside clicks against the previous completed viewport image rectangle.
	class GameplayFocus
	{
	public:
		// After ImGui::NewFrame: rejects other windows layered over the game image and popups.
		static bool IsPointerOverViewport(const char* viewportName);
		bool Capture(const InputState& input, bool running);
		void Update(const InputState& input, bool running, bool clickedOutside);
		void Release();
		bool IsCaptured() const
		{
			return m_Captured;
		}
		// Releasing focus updates the existing destination, producing releases once;
		// PlaySession consumes its edges normally. Native input is never modified.
		void Route(InputState& destination, const InputState& input) const;
		// Current ImGui context required; call before NewFrame. Ordinary editor
		// keyboard navigation is enabled whenever gameplay does not own the keyboard.
		void ApplyNavigation() const;

	private:
		bool m_Captured = false;
	};
}
