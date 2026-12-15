#include "Aster/Input/InputState.h"
#include "Aster/Physics/FixedStepClock.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/TransformComponent.h"
#include "Aster/Scripting/ScriptWorld.h"
#include <iostream>
#include <limits>
#include <source_location>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Input check failed at line " + std::to_string(location.line()));
	}
	template <typename Function>
	void Reject(Function&& function)
	{
		try
		{
			function();
		}
		catch (const std::invalid_argument&)
		{
			return;
		}
		throw std::runtime_error("Expected input rejection");
	}
}
int main()
{
	try
	{
		for (int index = 0; index < static_cast<int>(Aster::Key::Count); ++index)
		{
			auto key = static_cast<Aster::Key>(index);
			Check(!Aster::GetKeyName(key).empty() && Aster::ParseKey(Aster::GetKeyName(key)) == key);
		}
		for (int index = 0; index < static_cast<int>(Aster::MouseButton::Count); ++index)
		{
			auto button = static_cast<Aster::MouseButton>(index);
			Check(Aster::ParseMouseButton(Aster::GetMouseButtonName(button)) == button);
		}
		Reject([] { Aster::ParseKey("a"); });
		Reject([] { Aster::ParseMouseButton("Unknown"); });
		Aster::InputState mapped;
		Check(!mapped.GetCursorRay() && !mapped.GetViewportSize());
		Aster::CameraComponent camera;
		Aster::TransformComponent transform;
		transform.Position = {2, 3, 20};
		const auto matrix = camera.GetProjection(2) * transform.GetViewMatrix();
		mapped.SetViewport({{100, 200}, {800, 400}, matrix});
		mapped.SetCursorPosition({500, 400});
		const auto ray = mapped.GetCursorRay();
		Check(ray && glm::length(ray->Direction - glm::dvec3(0, 0, -1)) < 0.00001);
		Check(std::abs(ray->Origin.x - 2) < 0.00001 && std::abs(ray->Origin.y - 3) < 0.00001);
		for (float scale : {1e-12f, 1e20f})
		{
			mapped.SetViewport({{100, 200}, {800, 400}, matrix * scale});
			Check(mapped.GetCursorRay() && glm::length(mapped.GetCursorRay()->Direction - ray->Direction) < 0.00001);
		}
		mapped.SetViewport({{100, 200}, {800, 400}, matrix});
		// Nonzero origin handles editor docking and presentation bars. Bounds are half open.
		for (auto point : {glm::dvec2(99, 200), glm::dvec2(100, 199), glm::dvec2(900, 300), glm::dvec2(200, 600)})
		{
			mapped.SetCursorPosition(point);
			Check(!mapped.GetCursorRay());
		}
		mapped.SetCursorPosition({100, 200});
		Check(mapped.GetCursorRay()->Direction.x < 0 && mapped.GetCursorRay()->Direction.y > 0);
		// Logical pixels can be any DPI: proportional resize leaves the ray unchanged.
		mapped.SetCursorPosition({700, 450});
		const auto oldRay = mapped.GetCursorRay();
		mapped.SetViewport({{200, 400}, {1600, 800}, matrix});
		mapped.SetCursorPosition({1400, 900});
		Check(glm::length(mapped.GetCursorRay()->Direction - oldRay->Direction) < 0.000001);
		// Project/unproject an off-center world point with a rotated camera.
		transform.Rotation = glm::angleAxis(0.2f, glm::vec3(0, 1, 0));
		const auto rotated = camera.GetProjection(2) * transform.GetViewMatrix();
		const glm::vec3 target{0, 1, 0};
		auto clip = rotated * glm::vec4(target, 1);
		const auto uv = glm::vec2(clip) / clip.w * 0.5f + 0.5f;
		mapped.SetViewport({{25, 35}, {1000, 500}, rotated});
		mapped.SetCursorPosition(glm::dvec2(25, 35) + glm::dvec2(uv) * glm::dvec2(1000, 500));
		const auto picked = mapped.GetCursorRay();
		const auto planePoint = picked->Origin + picked->Direction * (-picked->Origin.z / picked->Direction.z);
		Check(glm::length(planePoint - glm::dvec3(target)) < 0.0001);
		Reject([&] { mapped.SetViewport({{0, 0}, {0, 100}, matrix}); });
		Reject([&] { mapped.SetViewport({{0, 0}, {100, 100}, glm::mat4(0)}); });
		auto invalid = matrix;
		invalid[0][0] = std::numeric_limits<float>::quiet_NaN();
		Reject([&] { mapped.SetViewport({{0, 0}, {100, 100}, invalid}); });
		Check(glm::length(mapped.GetCursorRay()->Direction - picked->Direction) < 0.000001);
		mapped.EndTick();
		mapped.SetCursorPosition({10, 10});
		mapped.SetMouseButton(Aster::MouseButton::Left, true);
		mapped.SetCursorPosition({525, 285});
		Check(!mapped.GetMousePressRay(Aster::MouseButton::Left) && mapped.GetCursorRay());
		mapped.SetMouseButton(Aster::MouseButton::Left, false);
		mapped.EndTick();
		mapped.SetMouseButton(Aster::MouseButton::Left, true);
		const auto clickRay = mapped.GetMousePressRay(Aster::MouseButton::Left);
		mapped.SetCursorPosition({10, 10});
		Check(clickRay && mapped.GetMousePressRay(Aster::MouseButton::Left) && !mapped.GetCursorRay());
		mapped.EndTick();
		Check(!mapped.GetMousePressRay(Aster::MouseButton::Left));
		Reject([&] { mapped.GetMousePressRay(Aster::MouseButton::Count); });
		auto blocked = Aster::InputViewport{{25, 35}, {1000, 500}, rotated};
		blocked.PointerEnabled = false;
		mapped.SetViewport(blocked);
		mapped.SetCursorPosition({525, 285});
		Check(!mapped.GetCursorRay() && mapped.GetViewportSize().has_value());
		mapped.SetFocused(false);
		Check(!mapped.GetCursorRay());
		mapped.SetFocused(true);
		mapped.ClearViewport();
		Check(!mapped.GetViewportSize());
		Aster::InputState input;
		Reject([&] { input.SetKey(Aster::Key::Count, true); });
		Reject([&] { input.IsMouseDown(static_cast<Aster::MouseButton>(-1)); });
		Reject([&] { input.SetCursorPosition({std::numeric_limits<double>::infinity(), 0}); });
		Reject([&] { input.AddScroll({0, std::numeric_limits<double>::quiet_NaN()}); });
		input.SetKey(Aster::Key::A, true);
		input.SetKey(Aster::Key::A, true);
		Check(input.IsKeyDown(Aster::Key::A) && input.WasKeyPressed(Aster::Key::A));
		input.EndTick();
		input.SetKey(Aster::Key::A, true);
		Check(input.IsKeyDown(Aster::Key::A) && !input.WasKeyPressed(Aster::Key::A));
		input.SetKey(Aster::Key::A, false);
		Check(!input.IsKeyDown(Aster::Key::A) && input.WasKeyReleased(Aster::Key::A));
		input.SetKey(Aster::Key::Space, true);
		input.SetKey(Aster::Key::Space, false);
		Check(input.WasKeyPressed(Aster::Key::Space) && input.WasKeyReleased(Aster::Key::Space));
		input.SetMouseButton(Aster::MouseButton::Left, true);
		input.SetCursorPosition({12.5, -6});
		input.AddScroll({1, 2});
		input.AddScroll({-0.5, 3});
		Check(input.GetCursorPosition() == glm::dvec2(12.5, -6) && input.GetScroll() == glm::dvec2(0.5, 5));
		input.SetFocused(false);
		Check(!input.IsFocused() && !input.IsMouseDown(Aster::MouseButton::Left) &&
			  input.WasMouseReleased(Aster::MouseButton::Left));
		Check(!input.WasKeyPressed(Aster::Key::Space) && input.GetScroll() == glm::dvec2(0));
		input.SetKey(Aster::Key::B, true);
		Check(!input.IsKeyDown(Aster::Key::B));
		input.SetFocused(true);
		input.EndTick();
		input.AddScroll({std::numeric_limits<double>::max(), -std::numeric_limits<double>::max()});
		Check(input.GetScroll() == glm::dvec2(10000, -10000));
		input.EndTick();
		Aster::Scene scene;
		for (int index = 0; index < 2; ++index)
			scene.AddComponent<Aster::ScriptComponent>(scene.CreateEntity(), "Input.lua");
		Aster::ScriptWorld scripts(
			scene,
			[](std::string_view)
			{
				return R"(
assert(Aster.Input.GetCursorRay() == nil)
assert(Aster.Input.GetViewportSize() == nil)
local presses = 0
local mousePresses = 0
return {OnUpdate = function(self)
 assert(Aster.Input.IsFocused())
 if Aster.Input.WasKeyPressed('Space') then presses = presses + 1 end
 assert(Aster.Input.IsKeyDown('Space') ~= Aster.Input.WasKeyReleased('Space'))
 assert(Aster.Input.IsMouseDown('Right') ~= Aster.Input.WasMouseReleased('Right'))
 if Aster.Input.WasMousePressed('Right') then mousePresses = mousePresses + 1 end
 local x,y = Aster.Input.GetCursorPosition(); assert(x == 12.5 and y == -6)
 local sx,sy = Aster.Input.GetScroll()
 if Aster.Input.WasKeyPressed('Space') then assert(sx == 0.5 and sy == 2) else assert(sx == 0 and sy == 0) end
 self:SetName(tostring(presses) .. ':' .. tostring(mousePresses))
end})";
			},
			nullptr, {}, nullptr, &input);
		input.SetKey(Aster::Key::Space, true);
		input.SetMouseButton(Aster::MouseButton::Right, true);
		input.AddScroll({0.5, 2});
		Aster::FixedStepClock clock;
		Check(clock.Advance(0.001, [] {}).Steps == 0);
		Check(input.WasKeyPressed(Aster::Key::Space));
		auto result = clock.Advance(3 * Aster::FixedStepClock::Delta,
									[&]
									{
										scripts.Step();
										input.EndTick();
									});
		Check(result.Steps == 3);
		input.SetKey(Aster::Key::Space, false);
		input.SetMouseButton(Aster::MouseButton::Right, false);
		scripts.Step();
		input.EndTick();
		for (auto entity : scene.GetEntities())
			Check(scene.GetComponent<Aster::TagComponent>(entity).Tag == "1:1");
		scripts.Stop();
		std::cout << "Input transitions, focus, bounds, fixed-step consumption and shared Lua snapshots passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
