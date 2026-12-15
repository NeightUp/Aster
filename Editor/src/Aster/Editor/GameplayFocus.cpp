#include "Aster/Editor/GameplayFocus.h"
#include <imgui.h>
#include <imgui_internal.h>
#include <stdexcept>

namespace Aster
{
	bool GameplayFocus::IsPointerOverViewport(const char* viewportName)
	{
		const auto* context = ImGui::GetCurrentContext();
		if (!context || !viewportName)
			throw std::invalid_argument("Viewport routing requires an ImGui context and name");
		const auto* viewport = ImGui::FindWindowByName(viewportName);
		return viewport && context->HoveredWindow == viewport && context->OpenPopupStack.empty();
	}
	bool GameplayFocus::Capture(const InputState& input, bool running)
	{
		if (!running || !input.IsFocused() || input.IsKeyDown(Key::Escape))
			return false;
		m_Captured = true;
		return true;
	}
	void GameplayFocus::Release()
	{
		m_Captured = false;
	}
	void GameplayFocus::Update(const InputState& input, bool running, bool clickedOutside)
	{
		if (!running || !input.IsFocused() || input.WasKeyPressed(Key::Escape) || clickedOutside)
			Release();
	}
	void GameplayFocus::Route(InputState& destination, const InputState& input) const
	{
		if (m_Captured && input.IsFocused())
			destination = input;
		else
			destination.SetFocused(false);
	}
	void GameplayFocus::ApplyNavigation() const
	{
		if (!ImGui::GetCurrentContext())
			throw std::logic_error("Gameplay navigation requires the current ImGui context");
		auto& io = ImGui::GetIO();
		if (m_Captured)
			io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
		else
			io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	}
}
