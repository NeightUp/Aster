#include "Aster/Editor/EditorBranding.h"
#include <imgui_internal.h>
#include <iostream>
#include <limits>
#include <source_location>
#include <stdexcept>
#include <string>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Editor branding check failed at " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected branding rejection");
	}
	struct Context
	{
		ImGuiContext* Previous = ImGui::GetCurrentContext();
		ImGuiContext* Owned = ImGui::CreateContext();
		Context()
		{
			ImGui::SetCurrentContext(Owned);
		}
		~Context()
		{
			ImGui::DestroyContext(Owned);
			ImGui::SetCurrentContext(Previous);
		}
	};
}
int main()
{
	try
	{
		const auto icon = Aster::GetEditorIcon();
		Check(icon.Size == 64 && icon.Pixels.size() == 64 * 64 * 4);
		Check(icon.Pixels.data() == Aster::GetEditorIcon().Pixels.data());
		Check(icon.Pixels[3] == 0 && icon.Pixels[icon.Pixels.size() - 1] == 0);
		size_t gold = 0, blue = 0, darkBlue = 0, planet = 0, antialiased = 0;
		for (size_t index = 0; index < icon.Pixels.size(); index += 4)
		{
			gold += icon.Pixels[index] > 220 && icon.Pixels[index + 1] > 150 && icon.Pixels[index + 2] < 100;
			blue += icon.Pixels[index + 2] > 200 && icon.Pixels[index] < 150 && icon.Pixels[index + 3] == 255;
			darkBlue += icon.Pixels[index] < 80 && icon.Pixels[index + 1] > 100 && icon.Pixels[index + 2] > 150;
			planet += icon.Pixels[index] > 170 && icon.Pixels[index + 1] > 210 && icon.Pixels[index + 2] > 230;
			antialiased += icon.Pixels[index + 3] > 0 && icon.Pixels[index + 3] < 255;
		}
		Check(gold > 40 && blue > 300 && darkBlue > 100 && planet > 8 && antialiased > 0);
		Reject([] { Aster::DrawEditorWordmark(); });
		Context context;
		auto& io = ImGui::GetIO();
		io.IniFilename = nullptr;
		io.DisplaySize = {800, 600};
		io.DeltaTime = 1.0f / 60;
		unsigned char* pixels;
		int width, height;
		io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
		ImGui::NewFrame();
		ImGui::Begin("Branding");
		const auto vertices = ImGui::GetWindowDrawList()->VtxBuffer.Size;
		Aster::DrawEditorWordmark(32);
		Check(ImGui::GetItemRectSize().y == 32 && ImGui::GetItemRectSize().x > 32);
		Check(ImGui::GetWindowDrawList()->VtxBuffer.Size > vertices);
		for (float invalid : {-1.0f, 257.0f, std::numeric_limits<float>::quiet_NaN()})
			Reject([&] { Aster::DrawEditorWordmark(invalid); });
		ImGui::End();
		ImGui::Render();
		Reject([] { Aster::DrawEditorWordmark(); });
		std::cout << "Editor icon ownership, pixels and wordmark passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
