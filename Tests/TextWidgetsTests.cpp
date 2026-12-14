#include "Aster/Editor/TextWidgets.h"
#include <array>
#include <imgui_internal.h>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Text widget check failed at line " + std::to_string(location.line()));
	}
	struct Harness
	{
		ImGuiContext* Previous = ImGui::GetCurrentContext();
		ImGuiContext* Context = ImGui::CreateContext();
		Aster::TextWidgets Widgets;
		std::array<char, 128> Buffer{};
		std::string Clipboard;
		ImGuiID ID = 0;
		ImRect Field;
		ImGuiInputTextFlags Flags = 0;
		bool Disabled = false;
		bool Changed = false;
		bool RebuildBuffer = false;
		int Numeric = 0;
		float Number = 1.25f;
		uint32_t Unsigned = 7;
		std::array<float, 4> Vector{1, 2, 3, 4};
		float Width = 600, ItemWidth = -1, FontScale = 1;
		bool Responsive = false;
		Harness()
		{
			ImGui::SetCurrentContext(Context);
			auto& io = ImGui::GetIO();
			io.IniFilename = nullptr;
			io.DisplaySize = {800, 600};
			io.DeltaTime = 1.0f / 60;
			io.ConfigInputTrickleEventQueue = false;
			io.ConfigMacOSXBehaviors = false;
			// Keep the original bitmap metrics explicit; scaling during this fixture
			// must not change ImGui's implicit default-font selection heuristic.
			io.Fonts->AddFontDefaultBitmap();
			unsigned char* pixels = nullptr;
			int width = 0, height = 0;
			io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
			auto& platform = ImGui::GetPlatformIO();
			platform.Platform_ClipboardUserData = this;
			platform.Platform_GetClipboardTextFn = [](ImGuiContext*)
			{ return static_cast<Harness*>(ImGui::GetPlatformIO().Platform_ClipboardUserData)->Clipboard.c_str(); };
			platform.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* text)
			{ static_cast<Harness*>(ImGui::GetPlatformIO().Platform_ClipboardUserData)->Clipboard = text; };
			std::string("Alpha").copy(Buffer.data(), Buffer.size() - 1);
			Frame();
			Frame();
		}
		~Harness()
		{
			ImGui::SetCurrentContext(Context);
			ImGui::DestroyContext(Context);
			ImGui::SetCurrentContext(Previous);
		}
		void Frame()
		{
			ImGui::GetStyle().FontScaleMain = FontScale;
			if (RebuildBuffer)
			{
				Buffer.fill(0);
				std::string("Alpha").copy(Buffer.data(), Buffer.size() - 1);
			}
			ImGui::NewFrame();
			ImGui::SetNextWindowPos({20, 20});
			ImGui::SetNextWindowSize({Width, 250});
			ImGui::Begin("Fields", nullptr, ImGuiWindowFlags_NoSavedSettings);
			ID = ImGui::GetID("Text");
			ImGui::BeginDisabled(Disabled);
			Widgets.SetResponsiveLabels(Responsive);
			if (ItemWidth >= 0)
				ImGui::SetNextItemWidth(ItemWidth);
			if (Numeric == 1)
				Changed = Widgets.InputFloat("Text", &Number, "%.3f", Flags);
			else if (Numeric == 2)
				Changed = Widgets.InputUnsigned("Text", &Unsigned);
			else if (Numeric == 3 || Numeric == 4)
			{
				ImGui::PushID("Text");
				ImGui::PushID(0);
				ID = ImGui::GetID("");
				ImGui::PopID();
				ImGui::PopID();
				Changed = Numeric == 3 ? Widgets.InputFloat3("Text", Vector.data(), "%.3f", Flags)
									   : Widgets.InputFloat4("Text", Vector.data(), "%.3f", Flags);
			}
			else
				Changed = Widgets.InputText("Text", Buffer.data(), Buffer.size(), Flags);
			Field = {ImGui::GetItemRectMin(), ImGui::GetItemRectMax()};
			ImGui::EndDisabled();
			ImGui::End();
			ImGui::Render();
		}
		void Click(ImVec2 position, int button = 0)
		{
			auto& io = ImGui::GetIO();
			io.AddMousePosEvent(position.x, position.y);
			Frame();
			io.AddMouseButtonEvent(button, true);
			Frame();
			io.AddMouseButtonEvent(button, false);
			Frame();
		}
		void Open()
		{
			Click({Field.Min.x + 20, Field.Min.y + 7}, 1);
			Frame();
			Frame();
			Check(Context->OpenPopupStack.Size == 1);
		}
		void Choose(int row)
		{
			auto* popup = Context->OpenPopupStack.back().Window;
			Check(popup != nullptr);
			const auto& style = ImGui::GetStyle();
			const float line = ImGui::GetFontSize() + style.ItemSpacing.y;
			// Rows: Undo, separator, Cut, Copy, Paste, Delete, separator, Select All.
			const float separator = style.ItemSpacing.y + 1;
			float y = popup->Pos.y + style.WindowPadding.y + line * (static_cast<float>(row) + 0.5f);
			if (row >= 1)
				y += separator;
			if (row >= 5)
				y += separator;
			Click({popup->Pos.x + 40, y});
			Frame();
		}
		void Key(ImGuiKey key, bool control = false)
		{
			auto& io = ImGui::GetIO();
			if (control)
				io.AddKeyEvent(ImGuiMod_Ctrl, true);
			io.AddKeyEvent(key, true);
			Frame();
			io.AddKeyEvent(key, false);
			if (control)
				io.AddKeyEvent(ImGuiMod_Ctrl, false);
			Frame();
		}
	};
}

int main()
{
	try
	{
		Aster::TextWidgets widgets;
		char buffer[4]{};
		bool rejected = false;
		try
		{
			widgets.InputText("Missing context", buffer, sizeof(buffer));
		}
		catch (const std::invalid_argument&)
		{
			rejected = true;
		}
		Check(rejected);
		Harness h;
		char unterminated[3]{'a', 'b', 'c'};
		rejected = false;
		try
		{
			widgets.InputText("Invalid buffer", unterminated, sizeof(unterminated));
		}
		catch (const std::invalid_argument&)
		{
			rejected = true;
		}
		Check(rejected);
		h.Open();	 // Right-click must activate an initially inactive text field.
		h.Choose(5); // Select All.
		Check(ImGui::GetInputTextState(h.ID)->HasSelection());
		h.Open();
		h.Choose(2); // Copy.
		Check(h.Clipboard == "Alpha");
		h.Clipboard = "\xC3\xA9-\xE4\xB8\xAD\xF0\x9F\x8C\x9F";
		const auto unicode = h.Clipboard;
		h.Open();
		h.Choose(3); // Paste is one native undo transaction.
		Check(h.Buffer.data() == unicode);
		ImGui::GetInputTextState(h.ID)->SetSelection(6, 3);
		h.Open();
		h.Choose(2);
		Check(h.Clipboard == "\xE4\xB8\xAD");
		h.Open();
		h.Choose(0);
		Check(std::string(h.Buffer.data()) == "Alpha");
		h.Key(ImGuiKey_Y, true);
		Check(h.Buffer.data() == unicode);
		h.Key(ImGuiKey_A, true);
		h.Open();
		h.Choose(1);
		Check(h.Clipboard == unicode && h.Buffer[0] == 0);
		h.Key(ImGuiKey_Z, true);
		Check(h.Buffer.data() == unicode);
		h.Key(ImGuiKey_A, true);
		h.Open();
		h.Choose(4);
		Check(h.Buffer[0] == 0);
		{
			Harness readOnly;
			readOnly.Flags = ImGuiInputTextFlags_ReadOnly;
			readOnly.Open();
			readOnly.Choose(5);
			readOnly.Open();
			readOnly.Choose(2);
			Check(readOnly.Clipboard == "Alpha");
			readOnly.Clipboard = "Replacement";
			readOnly.Open();
			readOnly.Choose(3);
			Check(std::string(readOnly.Buffer.data()) == "Alpha");
			Check(readOnly.Context->OpenPopupStack.Size == 1);
			readOnly.Key(ImGuiKey_Escape);
			readOnly.Disabled = true;
			readOnly.Click({readOnly.Field.Min.x + 10, readOnly.Field.Min.y + 7}, 1);
			Check(readOnly.Context->OpenPopupStack.empty());
		}
		{
			Harness bounded;
			bounded.Open();
			bounded.Choose(5);
			bounded.Clipboard.assign(128, 'x');
			bounded.Open();
			bounded.Choose(3);
			Check(std::string(bounded.Buffer.data()) == "Alpha");
			bounded.Key(ImGuiKey_Escape);
			bounded.Clipboard = "\xC0\xAF"; // Malformed UTF-8 cannot replace a selection.
			bounded.Open();
			bounded.Choose(3);
			Check(std::string(bounded.Buffer.data()) == "Alpha");
			bounded.Key(ImGuiKey_Escape);
			bounded.Clipboard = "\xEF\xBF\xBD"; // A valid replacement character is still valid Unicode.
			bounded.Open();
			bounded.Choose(3);
			Check(std::string(bounded.Buffer.data()) == bounded.Clipboard);
		}
		{
			Harness numeric;
			numeric.Numeric = 1;
			numeric.Frame();
			numeric.Open();
			numeric.Choose(5);
			numeric.Clipboard = "2.5e1";
			numeric.Open();
			numeric.Choose(3);
			Check(numeric.Number == 25.0f);
			numeric.Open();
			numeric.Choose(0);
			Check(numeric.Number == 1.25f);
		}
		for (int mode : {2, 3, 4})
		{
			Harness numeric;
			numeric.Numeric = mode;
			numeric.Frame();
			numeric.Open();
			numeric.Choose(5);
			numeric.Clipboard = "42";
			numeric.Open();
			numeric.Choose(3);
			Check(mode == 2 ? numeric.Unsigned == 42 : numeric.Vector[0] == 42);
			Check(numeric.Vector[1] == 2 && numeric.Vector[2] == 3 && numeric.Vector[3] == 4);
		}
		{
			Harness enter;
			enter.Responsive = true;
			enter.Width = 200;
			enter.ItemWidth = 1;
			enter.Flags = ImGuiInputTextFlags_EnterReturnsTrue;
			enter.RebuildBuffer = true; // Inspector callers rebuild from the document until Enter.
			enter.Frame();
			enter.Frame();
			enter.Open();
			enter.Choose(5);
			enter.Clipboard = "New name";
			enter.Open();
			enter.Choose(3);
			Check(std::string(enter.Buffer.data()) == "New name" && !enter.Changed);
			const auto owner = enter.ID;
			enter.Width = 600;
			enter.ItemWidth = 400;
			enter.Frame();
			Check(enter.ID == owner && std::string(enter.Buffer.data()) == "New name" && !enter.Changed);
			ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, true);
			enter.Frame();
			Check(enter.Changed);
		}
		{
			Harness responsive;
			responsive.Responsive = true;
			responsive.Width = 200;
			responsive.ItemWidth = 1;
			responsive.Frame();
			responsive.Frame();
			Check(responsive.Field.GetWidth() > 150 && responsive.Field.GetWidth() < responsive.Width);
			const auto owner = responsive.ID;
			responsive.Open();
			responsive.Choose(5);
			responsive.Clipboard = "Reflowed name";
			responsive.Open();
			responsive.Choose(3);
			Check(std::string(responsive.Buffer.data()) == "Reflowed name");
			responsive.Width = 600;
			responsive.ItemWidth = 400;
			responsive.Frame();
			responsive.Frame();
			Check(responsive.ID == owner && ImGui::GetInputTextState(owner) != nullptr);
			responsive.Open();
			responsive.Choose(0);
			Check(std::string(responsive.Buffer.data()) == "Alpha");
		}
		{
			Harness responsive;
			responsive.Numeric = 1;
			responsive.Responsive = true;
			responsive.Width = 200;
			responsive.ItemWidth = 1;
			responsive.Frame();
			responsive.Frame();
			responsive.Open();
			responsive.Choose(5);
			responsive.Clipboard = "12.5";
			responsive.Open();
			responsive.Choose(3);
			Check(responsive.Number == 12.5f);
			const auto owner = responsive.ID;
			responsive.Width = 600;
			responsive.ItemWidth = 400;
			responsive.Frame();
			responsive.Frame();
			Check(responsive.ID == owner);
			responsive.Open();
			responsive.Choose(0);
			Check(responsive.Number == 1.25f);
		}
		{
			Harness responsive;
			responsive.Numeric = 4;
			responsive.Flags = ImGuiInputTextFlags_EnterReturnsTrue;
			responsive.Responsive = true;
			responsive.Width = 150;
			responsive.ItemWidth = 1;
			responsive.Frame();
			responsive.Frame();
			Check(responsive.Field.GetHeight() > ImGui::GetFrameHeight() * 2);
			Check(responsive.Field.GetWidth() < responsive.Width);
			const auto owner = responsive.ID;
			responsive.Click(
				{responsive.Field.Min.x + 10, responsive.Field.Min.y + ImGui::GetTextLineHeightWithSpacing() + 7});
			Check(responsive.Context->ActiveId == owner);
			responsive.Key(ImGuiKey_A, true);
			responsive.Clipboard = "42";
			responsive.Key(ImGuiKey_V, true);
			Check(responsive.Vector[0] == 1);
			responsive.Key(ImGuiKey_Enter);
			Check(responsive.Vector == std::array<float, 4>{42, 2, 3, 4});
			responsive.Width = 600;
			responsive.ItemWidth = 400;
			responsive.Frame();
			responsive.Frame();
			Check(responsive.ID == owner);
		}
		{
			Harness scaled;
			scaled.Responsive = true;
			scaled.FontScale = 2;
			scaled.Width = 200;
			scaled.ItemWidth = 1;
			scaled.Frame();
			scaled.Frame();
			Check(scaled.Field.GetWidth() > 150 && scaled.Field.GetWidth() < scaled.Width);
			scaled.Numeric = 4;
			scaled.Frame();
			scaled.Frame();
			Check(scaled.Field.GetHeight() > ImGui::GetFrameHeight() * 2);
			Check(scaled.Field.GetWidth() < scaled.Width);
		}
		{
			Harness validation;
			validation.Widgets.SetResponsiveLabels(true);
			ImGui::NewFrame();
			ImGui::Begin("Validation");
			auto* window = ImGui::GetCurrentWindow();
			const int ids = window->IDStack.Size, widths = window->DC.ItemWidthStack.Size;
			const int groups = validation.Context->GroupStack.Size;
			const auto flags = validation.Context->NextItemData.ItemFlagsSet;
			auto reject = [&](auto function)
			{
				bool invalidArgument = false;
				try
				{
					function();
				}
				catch (const std::invalid_argument&)
				{
					invalidArgument = true;
				}
				Check(invalidArgument && window->IDStack.Size == ids && window->DC.ItemWidthStack.Size == widths &&
					  validation.Context->GroupStack.Size == groups &&
					  validation.Context->NextItemData.ItemFlagsSet == flags);
			};
			reject([&] { validation.Widgets.InputFloat3("Vector", validation.Vector.data(), nullptr); });
			reject([&] { validation.Widgets.InputFloat3(nullptr, validation.Vector.data()); });
			reject(
				[&]
				{
					validation.Widgets.InputFloat4("Vector", validation.Vector.data(), "%.3f",
												   ImGuiInputTextFlags_CallbackAlways);
				});
			reject(
				[&]
				{
					validation.Widgets.InputFloat("Number", &validation.Number, "%.3f",
												  ImGuiInputTextFlags_CallbackAlways);
				});
			ImGui::End();
			ImGui::Render();
			reject([&] { validation.Widgets.InputFloat("No frame", &validation.Number); });
		}
		std::cout << "Text editing context menus passed\n";
	}
	catch (const std::exception& exception)
	{
		std::cerr << exception.what() << '\n';
		return 1;
	}
}
