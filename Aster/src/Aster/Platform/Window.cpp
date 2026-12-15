#include "Aster/Platform/Window.h"

#include <GLFW/glfw3.h>
#ifdef __APPLE__
#include "Aster/Renderer/VulkanLibrary.h"
#include <vulkan/vulkan.hpp>
#endif

#include <cmath>
#include <optional>
#include <stdexcept>

namespace Aster
{

	namespace
	{
		size_t s_WindowCount = 0;
		static_assert(GLFW_KEY_Z - GLFW_KEY_A == static_cast<int>(Key::Z) - static_cast<int>(Key::A));
		static_assert(GLFW_MOUSE_BUTTON_LEFT == static_cast<int>(MouseButton::Left) &&
					  GLFW_MOUSE_BUTTON_RIGHT == static_cast<int>(MouseButton::Right) &&
					  GLFW_MOUSE_BUTTON_MIDDLE == static_cast<int>(MouseButton::Middle));
		static_assert(GLFW_MOUSE_BUTTON_LAST + 1 == static_cast<int>(MouseButton::Count));
		std::optional<Key> MapKey(int key)
		{
			if (key >= GLFW_KEY_A && key <= GLFW_KEY_Z)
				return static_cast<Key>(static_cast<int>(Key::A) + key - GLFW_KEY_A);
			if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)
				return static_cast<Key>(static_cast<int>(Key::D0) + key - GLFW_KEY_0);
			if (key >= GLFW_KEY_F1 && key <= GLFW_KEY_F12)
				return static_cast<Key>(static_cast<int>(Key::F1) + key - GLFW_KEY_F1);
			switch (key)
			{
			case GLFW_KEY_SPACE:
				return Key::Space;
			case GLFW_KEY_ENTER:
				return Key::Enter;
			case GLFW_KEY_ESCAPE:
				return Key::Escape;
			case GLFW_KEY_TAB:
				return Key::Tab;
			case GLFW_KEY_BACKSPACE:
				return Key::Backspace;
			case GLFW_KEY_DELETE:
				return Key::Delete;
			case GLFW_KEY_LEFT:
				return Key::Left;
			case GLFW_KEY_RIGHT:
				return Key::Right;
			case GLFW_KEY_UP:
				return Key::Up;
			case GLFW_KEY_DOWN:
				return Key::Down;
			case GLFW_KEY_HOME:
				return Key::Home;
			case GLFW_KEY_END:
				return Key::End;
			case GLFW_KEY_PAGE_UP:
				return Key::PageUp;
			case GLFW_KEY_PAGE_DOWN:
				return Key::PageDown;
			case GLFW_KEY_LEFT_SHIFT:
				return Key::LeftShift;
			case GLFW_KEY_RIGHT_SHIFT:
				return Key::RightShift;
			case GLFW_KEY_LEFT_CONTROL:
				return Key::LeftControl;
			case GLFW_KEY_RIGHT_CONTROL:
				return Key::RightControl;
			case GLFW_KEY_LEFT_ALT:
				return Key::LeftAlt;
			case GLFW_KEY_RIGHT_ALT:
				return Key::RightAlt;
			case GLFW_KEY_LEFT_SUPER:
				return Key::LeftSuper;
			case GLFW_KEY_RIGHT_SUPER:
				return Key::RightSuper;
			default:
				return std::nullopt;
			}
		}
	}

	Window::Window(const WindowSettings& settings)
	{
		if (settings.Width <= 0 || settings.Height <= 0)
			throw std::invalid_argument("Window dimensions must be positive");
		if (s_WindowCount == 0)
		{
#ifdef __APPLE__
			// Process lifetime: GLFW keeps this entry point until glfwTerminate,
			// and windows can be recreated after all contexts have been destroyed.
			static vk::detail::DynamicLoader s_Library(GetVulkanLibraryPath());
			auto getProc = s_Library.getProcAddress<PFN_vkGetInstanceProcAddr>("vkGetInstanceProcAddr");
			if (!getProc)
				throw std::runtime_error("Vulkan loader entry point is unavailable");
			glfwInitVulkanLoader(getProc);
#endif
			if (!glfwInit())
				throw std::runtime_error("GLFW initialization failed; a working display is required");
		}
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
		// The window owns this pointer and callbacks. Dear ImGui's GLFW adapter
		// chains the previous callbacks without replacing the user pointer.
		glfwSetWindowUserPointer(m_Handle, this);
		m_Input.SetFocused(glfwGetWindowAttrib(m_Handle, GLFW_FOCUSED) != 0);
		double cursorX = 0, cursorY = 0;
		glfwGetCursorPos(m_Handle, &cursorX, &cursorY);
		if (std::isfinite(cursorX) && std::isfinite(cursorY) && std::abs(cursorX) <= 1e9 && std::abs(cursorY) <= 1e9)
			m_Input.SetCursorPosition({cursorX, cursorY});
		glfwSetKeyCallback(m_Handle,
						   [](GLFWwindow* handle, int key, int, int action, int)
						   {
							   if (action != GLFW_PRESS && action != GLFW_RELEASE)
								   return;
							   if (auto mapped = MapKey(key))
								   static_cast<Window*>(glfwGetWindowUserPointer(handle))
									   ->m_Input.SetKey(*mapped, action == GLFW_PRESS);
						   });
		glfwSetMouseButtonCallback(m_Handle,
								   [](GLFWwindow* handle, int button, int action, int)
								   {
									   if (button < 0 || button >= static_cast<int>(MouseButton::Count) ||
										   (action != GLFW_PRESS && action != GLFW_RELEASE))
										   return;
									   static_cast<Window*>(glfwGetWindowUserPointer(handle))
										   ->m_Input.SetMouseButton(static_cast<MouseButton>(button),
																	action == GLFW_PRESS);
								   });
		glfwSetCursorPosCallback(
			m_Handle,
			[](GLFWwindow* handle, double x, double y)
			{
				if (std::isfinite(x) && std::isfinite(y) && std::abs(x) <= 1e9 && std::abs(y) <= 1e9)
					static_cast<Window*>(glfwGetWindowUserPointer(handle))->m_Input.SetCursorPosition({x, y});
			});
		glfwSetScrollCallback(m_Handle,
							  [](GLFWwindow* handle, double x, double y)
							  {
								  if (std::isfinite(x) && std::isfinite(y))
									  static_cast<Window*>(glfwGetWindowUserPointer(handle))->m_Input.AddScroll({x, y});
							  });
		glfwSetWindowFocusCallback(
			m_Handle, [](GLFWwindow* handle, int focused)
			{ static_cast<Window*>(glfwGetWindowUserPointer(handle))->m_Input.SetFocused(focused != 0); });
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

	std::pair<int, int> Window::GetSize() const
	{
		int width = 0, height = 0;
		glfwGetWindowSize(m_Handle, &width, &height);
		return {width, height};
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
