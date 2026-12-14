#include "Aster/Editor/InspectorSections.h"
#include <imgui_internal.h>
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>
#include <stdexcept>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Inspector check failed at " + std::to_string(location.line()));
	}
	template <typename Function>
	void Reject(Function function)
	{
		try
		{
			function();
		}
		catch (const std::exception&)
		{
			return;
		}
		throw std::runtime_error("Expected rejection");
	}
}
int main()
{
	try
	{
		Aster::InspectorSections sections;
		nlohmann::json components = {{"Tag", {{"name", "Entity"}}}, {"Transform", nlohmann::json::object()}};
		Reject([&] { sections.Begin("Tag", "Tag", true); });
		Reject([&] { sections.DrawAddMenu("one", components); });
		Reject([&] { sections.Request("one", "Tag", components); });
		Reject([&] { sections.Request("one", "Unknown", components); });
		Reject([&] { sections.Request("", "Camera", components); });
		auto* previous = ImGui::GetCurrentContext();
		auto* context = ImGui::CreateContext();
		ImGui::SetCurrentContext(context);
		auto& io = ImGui::GetIO();
		io.IniFilename = nullptr;
		io.DisplaySize = {640, 800};
		io.DeltaTime = 1.0f / 60;
		io.ConfigInputTrickleEventQueue = false;
		unsigned char* pixels;
		int width, height;
		io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
		ImVec2 button{}, tag{};
		bool tagOpen = false, cameraOpen = false;
		auto frame = [&](const char* entity = "one", ImVec2 mouse = {-100, -100}, bool down = false)
		{
			io.AddMousePosEvent(mouse.x, mouse.y);
			io.AddMouseButtonEvent(0, down);
			ImGui::NewFrame();
			ImGui::SetNextWindowPos({0, 0});
			ImGui::SetNextWindowSize({500, 700});
			ImGui::Begin("Inspector");
			ImGui::PushID(entity);
			button = ImGui::GetCursorScreenPos();
			sections.DrawAddMenu(entity, components);
			tag = ImGui::GetCursorScreenPos();
			tagOpen = sections.Begin("Tag", "Tag", true);
			cameraOpen = sections.Begin("Camera", "Camera", components.contains("Camera"));
			Check(!sections.Begin("AudioSource", "Audio source", false));
			ImGui::PopID();
			ImGui::End();
			ImGui::Render();
		};
		frame();
		frame();
		Check(tagOpen && !cameraOpen);
		const ImVec2 tagClick{tag.x + 30, tag.y + 7};
		frame("one", tagClick, true);
		frame("one", tagClick, false);
		Check(!tagOpen);
		frame("two");
		Check(tagOpen); // Collapsed state belongs to the entity UUID.
		frame();
		Check(!tagOpen);
		const ImVec2 addClick{button.x + 40, button.y + 10};
		frame("one", addClick, true);
		frame("one", addClick, false);
		frame();
		Check(!context->OpenPopupStack.empty());
		auto* popup = context->OpenPopupStack.back().Window;
		Check(popup != nullptr);
		// Attached Tag/Transform are absent, so Camera is the first menu choice.
		const ImVec2 cameraClick{popup->Pos.x + 30, popup->Pos.y + ImGui::GetStyle().WindowPadding.y + 7};
		frame("one", cameraClick, true);
		frame("one", cameraClick, false);
		Check(sections.IsDraft("Camera") && cameraOpen);
		frame("two");
		Check(!sections.IsDraft("Camera") && !cameraOpen);
		sections.Request("two", "Camera", components);
		frame("two");
		Check(cameraOpen);
		components["Camera"] = nlohmann::json::object();
		frame("two");
		Check(cameraOpen && !sections.IsDraft("Camera"));
		Reject([&] { sections.Begin("Tag", "Tag", true); });
		ImGui::DestroyContext(context);
		ImGui::SetCurrentContext(previous);
		std::cout << "Inspector sections passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
