#include "Aster/Platform/Window.h"
// This callback test uses no OpenGL API or headers.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <iostream>
#include <stdexcept>

int main()
{
	try
	{
		Aster::Window window({640, 480, "Aster input adapter test", false});
		auto* handle = window.GetNativeHandle();
		if (window.GetSize() != std::pair(640, 480))
			throw std::runtime_error("Logical window size incorrect");
		window.Resize(800, 600);
		window.PollEvents();
		if (window.GetSize() != std::pair(800, 600))
			throw std::runtime_error("Logical resize mapping failed");
		auto key = glfwSetKeyCallback(handle, nullptr);
		glfwSetKeyCallback(handle, key);
		auto mouse = glfwSetMouseButtonCallback(handle, nullptr);
		glfwSetMouseButtonCallback(handle, mouse);
		auto cursor = glfwSetCursorPosCallback(handle, nullptr);
		glfwSetCursorPosCallback(handle, cursor);
		auto scroll = glfwSetScrollCallback(handle, nullptr);
		glfwSetScrollCallback(handle, scroll);
		auto focus = glfwSetWindowFocusCallback(handle, nullptr);
		glfwSetWindowFocusCallback(handle, focus);
		if (!key || !mouse || !cursor || !scroll || !focus)
			throw std::runtime_error("Input callbacks missing");
		// Invoke the installed adapter functions, without synthesizing OS input.
		focus(handle, GLFW_TRUE);
		key(handle, GLFW_KEY_RIGHT, 0, GLFW_PRESS, 0);
		mouse(handle, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0);
		cursor(handle, 25, 50);
		scroll(handle, 1, -2);
		const auto& input = window.GetInput();
		if (!input.WasKeyPressed(Aster::Key::Right) || !input.IsMouseDown(Aster::MouseButton::Left) ||
			input.GetCursorPosition() != glm::dvec2(25, 50) || input.GetScroll() != glm::dvec2(1, -2))
			throw std::runtime_error("GLFW input mapping failed");
		window.EndInputTick();
		key(handle, GLFW_KEY_RIGHT, 0, GLFW_REPEAT, 0);
		if (input.WasKeyPressed(Aster::Key::Right))
			throw std::runtime_error("Repeat created a second edge");
		key(handle, GLFW_KEY_UNKNOWN, 0, GLFW_PRESS, 0);
		mouse(handle, 999, GLFW_PRESS, 0);
		focus(handle, GLFW_FALSE);
		if (input.IsKeyDown(Aster::Key::Right) || !input.WasKeyReleased(Aster::Key::Right) ||
			!input.WasMouseReleased(Aster::MouseButton::Left))
			throw std::runtime_error("Focus loss left held input");
		std::cout << "GLFW callback mapping, repeat filtering and focus release passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
