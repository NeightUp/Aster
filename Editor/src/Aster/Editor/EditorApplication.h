#pragma once

#include <string_view>

struct GLFWwindow;

namespace Aster
{
	// Optional process-wide console attachment for the editor entry point only.
	// Construct before its try/catch, so error diagnostics precede final flushing.
	// The process-owned console association outlives CRT standard-stream teardown.
	// Redirected stdout/stderr are retained. Never hides or closes a parent console.
	class EditorConsole
	{
	public:
		EditorConsole() = default;
		~EditorConsole();
		EditorConsole(const EditorConsole&) = delete;
		EditorConsole& operator=(const EditorConsole&) = delete;
		void Open(bool requested);

	private:
		[[maybe_unused]] bool m_Attached = false;
	};
	// Main thread, after GLFW window creation. Windows taskbar/title icon is copied
	// by GLFW; the caller retains window ownership. Other platforms keep their icon.
	void ApplyEditorApplicationIcon(GLFWwindow* window);
	// After stderr reporting, show a Windows error dialog only when no console
	// or redirected output can display it. Never opens during captured launches.
	void ReportEditorError(std::string_view message) noexcept;
}
