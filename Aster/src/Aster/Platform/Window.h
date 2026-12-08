#pragma once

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
		void Resize(int width, int height);
		GLFWwindow* GetNativeHandle() const
		{
			return m_Handle;
		}

	private:
		GLFWwindow* m_Handle = nullptr;
	};

}
