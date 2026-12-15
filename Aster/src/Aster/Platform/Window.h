#pragma once
#include "Aster/Input/InputState.h"

#include <memory>
#include <string>
#include <utility>

struct GLFWwindow;

namespace Aster
{

	struct WindowSettings
	{
		int Width = 1280;
		int Height = 720;
		std::string Title = "Aster";
		bool Visible = true;
	};

	// All window operations, including construction and destruction, use the main thread.
	class Window
	{
	public:
		explicit Window(const WindowSettings& settings = {});
		~Window();
		Window(const Window&) = delete;
		Window& operator=(const Window&) = delete;
		void PollEvents();
		bool ShouldClose() const;
		void SetShouldClose(bool close);
		std::pair<int, int> GetFramebufferSize() const;
		std::pair<int, int> GetSize() const; // Logical content pixels, independent of framebuffer DPI.
		void Resize(int width, int height);
		const InputState& GetInput() const
		{
			return m_Input;
		}
		void EndInputTick()
		{
			m_Input.EndTick();
		}
		// User pointer/input callbacks are reserved; integrations must chain them.
		GLFWwindow* GetNativeHandle() const
		{
			return m_Handle;
		}

	private:
		GLFWwindow* m_Handle = nullptr;
		InputState m_Input;
	};

}
