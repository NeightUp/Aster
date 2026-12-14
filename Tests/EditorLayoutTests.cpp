#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Core/UUID.h"
#include "Aster/Editor/EditorLayout.h"
#include "Aster/Editor/EditorWorkspace.h"
#include <cstdio>
#include <fstream>
#include <imgui.h>
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Layout check failed at line " + std::to_string(location.line()));
	}
	template <typename Function>
	void Reject(Function&& function)
	{
		try
		{
			function();
		}
		catch (const std::exception&)
		{
			return;
		}
		throw std::runtime_error("Expected layout rejection");
	}
	void Write(const std::filesystem::path& path, std::string_view text)
	{
		std::ofstream output(path, std::ios::binary);
		output << text;
		output.close();
		Check(static_cast<bool>(output));
	}
	std::string Read(const std::filesystem::path& path)
	{
		std::ifstream input(path, std::ios::binary);
		Check(static_cast<bool>(input));
		return {std::istreambuf_iterator<char>(input), {}};
	}
	class Context
	{
	public:
		Context()
		{
			m_Previous = ImGui::GetCurrentContext();
			m_Context = ImGui::CreateContext();
			ImGui::SetCurrentContext(m_Context);
			auto& io = ImGui::GetIO();
			io.IniFilename = nullptr;
			io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
			io.DisplaySize = {800, 600};
			io.DeltaTime = 1.0f / 60.0f;
			unsigned char* pixels = nullptr;
			int width = 0, height = 0;
			io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
		}
		~Context()
		{
			ImGui::DestroyContext(m_Context);
			ImGui::SetCurrentContext(m_Previous);
		}
		Context(const Context&) = delete;
		Context& operator=(const Context&) = delete;

	private:
		ImGuiContext* m_Previous = nullptr;
		ImGuiContext* m_Context = nullptr;
	};
}
int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		Check(arguments.size() == 2);
		const auto root =
			std::filesystem::absolute(Aster::PathFromUTF8(arguments[1])) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root);
		const auto file = root / Aster::PathFromUTF8("Layout-\xE4\xB8\xAD\xE6\x96\x87.json");
		Reject([&] { Aster::EditorLayout invalid(std::string("bad") + '\0'); });
		Aster::EditorLayout noContext(file);
		Reject([&] { noContext.Load(); });
		Reject([&] { noContext.Save(); });
		Reject([&] { noContext.SetAppearance({}); });
		const auto workspace = root / "Workspace.json";
		for (int pass = 0; pass < 3; ++pass)
		{
			Context context;
			if (pass == 1)
				ImGui::GetIO().DisplaySize = {1000, 700};
			Aster::EditorLayout layout(workspace);
			layout.Load();
			if (pass == 0)
			{
				Aster::EditorAppearance appearance;
				appearance.Scale = 1.25f;
				appearance.Assets = false;
				appearance.Project = true;
				layout.SetAppearance(appearance);
			}
			Check(layout.GetAppearance().Scale == 1.25f && !layout.GetAppearance().Assets &&
				  layout.GetAppearance().Project);
			ImGui::NewFrame();
			Aster::DrawEditorWorkspace(pass == 2, 48, 24);
			const auto* viewport = ImGui::GetMainViewport();
			for (const char* panel : {"Hierarchy", "Viewport", "Inspector", "Assets", "Diagnostics", "Project"})
			{
				ImGui::Begin(panel);
				Check(ImGui::IsWindowDocked());
				const auto position = ImGui::GetWindowPos();
				const auto size = ImGui::GetWindowSize();
				Check(position.y >= viewport->WorkPos.y + 48 &&
					  position.y + size.y <= viewport->WorkPos.y + viewport->WorkSize.y - 24 + 1);
				ImGui::End();
			}
			ImGui::Render();
			layout.Save();
		}
		{
			Context context;
			Aster::EditorLayout layout(file), other(file);
			layout.Load();
			other.Load();
			{
				Context another;
				Reject([&] { layout.Save(); });
				Reject([&] { layout.SetAppearance({}); });
			}
			Reject([&] { layout.Load(); });
			ImGui::NewFrame();
			const auto dock = ImGui::DockSpaceOverViewport();
			ImGui::SetNextWindowPos({42, 55});
			ImGui::SetNextWindowSize({300, 200});
			ImGui::Begin("Scene");
			ImGui::End();
			ImGui::SetNextWindowDockID(dock);
			ImGui::Begin("Inspector");
			Check(ImGui::IsWindowDocked());
			ImGui::End();
			ImGui::Render();
			Aster::EditorLayout late(root / "Late.json");
			Reject([&] { late.Load(); });
			layout.Save();
			const auto saved = Read(file);
			Check(nlohmann::json::parse(saved)["ini"].get<std::string>().find("Pos=42,55") != std::string::npos);
			Reject([&] { other.Save(); });
			Check(Read(file) == saved);
		}
		{
			Context context;
			Aster::EditorLayout layout(file);
			layout.Load();
			ImGui::NewFrame();
			const auto dock = ImGui::DockSpaceOverViewport();
			ImGui::SetNextWindowPos({9, 9}, ImGuiCond_FirstUseEver);
			ImGui::Begin("Scene");
			Check(ImGui::GetWindowPos().x == 42 && ImGui::GetWindowPos().y == 55);
			ImGui::End();
			ImGui::Begin("Inspector");
			Check(ImGui::IsWindowDocked() && ImGui::GetWindowDockID() == dock);
			ImGui::End();
			ImGui::Render();
			Write(file, "external");
			Reject([&] { layout.Save(); });
			Check(Read(file) == "external");
			std::filesystem::remove(file);
			Reject([&] { layout.Save(); });
			Check(!std::filesystem::exists(file));
		}
		for (const auto& invalid : {std::string("{}"), std::string(256 * 1024 + 1, ' ')})
		{
			Write(file, invalid);
			Context context;
			Aster::EditorLayout layout(file);
			Reject([&] { layout.Load(); });
			Reject([&] { layout.Save(); });
			Check(Read(file) == invalid);
		}
		const nlohmann::json valid = {
			{"format", "aster.editor.layout"}, {"version", 1}, {"imguiVersion", IMGUI_VERSION_NUM}, {"ini", ""}};
		const auto version2 = nlohmann::json::parse(Read(workspace));
		Check(version2["version"] == 2);
		for (int invalidCase = 0; invalidCase < 5; ++invalidCase)
		{
			auto invalid = version2;
			if (invalidCase == 0)
				invalid["appearance"]["scale"] = 0.5;
			if (invalidCase == 1)
				invalid["appearance"]["scale"] = "large";
			if (invalidCase == 2)
				invalid["appearance"]["assets"] = 1;
			if (invalidCase == 3)
				invalid["appearance"].erase("viewport");
			if (invalidCase == 4)
				invalid["appearance"]["unknown"] = true;
			Write(file, invalid.dump());
			Context context;
			Aster::EditorLayout layout(file);
			Reject([&] { layout.Load(); });
			Check(Read(file) == invalid.dump());
		}
		for (const auto& change :
			 {nlohmann::json{{"version", 2}}, nlohmann::json{{"version", 1.0}},
			  nlohmann::json{{"imguiVersion", IMGUI_VERSION_NUM + 1}}, nlohmann::json{{"ini", nullptr}},
			  nlohmann::json{{"ini", std::string("bad") + '\0'}}})
		{
			auto invalid = valid;
			invalid.update(change);
			Write(file, invalid.dump());
			Context context;
			Aster::EditorLayout layout(file);
			Reject([&] { layout.Load(); });
			Check(Read(file) == invalid.dump());
		}
		const std::string dockRoot = "[Docking][Data]\nDockSpace ID=0x00000001 Pos=0,0 Size=800,600";
		const std::string left = "\nDockNode ID=0x00000002 Parent=0x00000001 SizeRef=400,600";
		const std::string right = "\nDockNode ID=0x00000003 Parent=0x00000001 SizeRef=400,600";
		auto identifier = [](unsigned value)
		{
			char text[11];
			std::snprintf(text, sizeof(text), "0x%08X", value);
			return std::string(text);
		};
		auto roots = [&](unsigned count)
		{
			std::string ini = "[Docking][Data]\n";
			for (unsigned index = 1; index <= count; ++index)
				ini += "DockSpace ID=" + identifier(index) + " Pos=0,0 Size=800,600\n";
			return ini;
		};
		auto chain = [&](unsigned depth)
		{
			std::string ini = dockRoot + " Split=X\n";
			for (unsigned level = 1; level <= depth; ++level)
			{
				const auto parent = identifier(level * 2 - 1);
				ini += "DockNode ID=" + identifier(level * 2) + " Parent=" + parent + " SizeRef=400,600\n";
				ini += "DockNode ID=" + identifier(level * 2 + 1) + " Parent=" + parent + " SizeRef=400,600";
				ini += level < depth ? " Split=X\n" : "\n";
			}
			return ini;
		};
		for (const auto& ini : {roots(256), chain(31)})
		{
			auto boundary = valid;
			boundary["ini"] = ini;
			Write(file, boundary.dump());
			Context context;
			Aster::EditorLayout layout(file);
			layout.Load();
			layout.Save();
		}
		for (const auto& ini : {roots(257), chain(32)})
		{
			auto excessive = valid;
			excessive["ini"] = ini;
			Write(file, excessive.dump());
			Context context;
			Aster::EditorLayout layout(file);
			Reject([&] { layout.Load(); });
			Check(Read(file) == excessive.dump());
		}
		{
			auto split = valid;
			split["ini"] = dockRoot + " Split=X" + left + right + "\n";
			Write(file, split.dump());
			Context context;
			Aster::EditorLayout layout(file);
			layout.Load();
			layout.Save();
		}
		for (const auto& ini :
			 {std::string("[Docking][Data]\nDockNode ID=0x00000001 Parent=0x00000001 SizeRef=1,1\n"),
			  std::string("[Docking][Data]\nDockNode ID=0x00000002 Parent=0x00000001 SizeRef=1,1\n"),
			  dockRoot + "\nDockSpace ID=0x00000001 Pos=0,0 Size=1,1\n", dockRoot + " Split=X" + left + "\n",
			  dockRoot + left + right + "\n", dockRoot + " Split=Z\n",
			  dockRoot + " Split=X" + left + right + "\nDockNode ID=0x00000004 Parent=0x00000001 SizeRef=1,1\n",
			  std::string("[Docking][Data]\nDockSpace ID=0x00000001 Split=X Pos=0,0 Size=800,600\n"),
			  std::string("[Docking][Data]\nDockSpace ID=0x00000001 Pos=0,0 Size=999999999999999999,1\n")})
		{
			auto invalid = valid;
			invalid["ini"] = ini;
			Write(file, invalid.dump());
			Context context;
			Aster::EditorLayout layout(file);
			Reject([&] { layout.Load(); });
			Check(Read(file) == invalid.dump());
		}
#ifndef _WIN32
		std::filesystem::create_symlink(file.filename(), root / "Link.json");
		{
			Context context;
			Aster::EditorLayout layout(root / "Link.json");
			Reject([&] { layout.Load(); });
		}
#endif
		for (const auto& entry : std::filesystem::directory_iterator(root))
			Check(Aster::PathToUTF8(entry.path().filename()).find(".aster-layout-") != 0);
		std::cout << "Layout roundtrip, native paths, conflicts, bounds and context ownership passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
