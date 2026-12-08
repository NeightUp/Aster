#include "Aster/Platform/Window.h"

#include <GLFW/glfw3.h>

#include <stdexcept>

namespace Aster
{

	namespace
	{
		size_t s_WindowCount = 0;
	}

	Window::Window(const WindowSettings& settings)
	{
		if (settings.Width <= 0 || settings.Height <= 0)
			throw std::invalid_argument("Window dimensions must be positive");
		if (s_WindowCount == 0 && !glfwInit())
			throw std::runtime_error("GLFW initialization failed; a working display is required");
		glfwDefaultWindowHints();
		glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
		glfwWindowHint(GLFW_VISIBLE, settings.Visible ? GLFW_TRUE : GLFW_FALSE);
		m_Handle = glfwCreateWindow(settings.Width, settings.Height, settings.Title.c_str(), nullptr, nullptr);
		if (!m_Handle)
		{
			if (s_WindowCount == 0)
				glfwTerminate();
			throw std::runtime_error("GLFW window creation failed");
		}
		++s_WindowCount;
	}

	Window::~Window()
	{
		glfwDestroyWindow(m_Handle);
		if (--s_WindowCount == 0)
			glfwTerminate();
	}

	void Window::PollEvents()
	{
		glfwPollEvents();
	}
	bool Window::ShouldClose() const
	{
		return glfwWindowShouldClose(m_Handle) != 0;
	}
	void Window::SetShouldClose(bool close)
	{
		glfwSetWindowShouldClose(m_Handle, close ? GLFW_TRUE : GLFW_FALSE);
	}

	std::pair<int, int> Window::GetFramebufferSize() const
	{
		int width = 0, height = 0;
		glfwGetFramebufferSize(m_Handle, &width, &height);
		return {width, height};
	}

	void Window::Resize(int width, int height)
	{
		if (width <= 0 || height <= 0)
			throw std::invalid_argument("Window dimensions must be positive");
		glfwSetWindowSize(m_Handle, width, height);
	}

}
