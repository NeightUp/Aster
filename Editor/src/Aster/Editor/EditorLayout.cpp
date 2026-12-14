#include "Aster/Editor/EditorLayout.h"
#include "Aster/Core/JsonDocument.h"
#include "Aster/Core/UUID.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <imgui.h>
#include <map>
#include <thread>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace Aster
{
	namespace
	{
		constexpr size_t s_MaxBytes = 256 * 1024;
		void ValidateDocking(std::string_view ini)
		{
			struct Node
			{
				unsigned Depth = 0, Children = 0;
				bool Split = false;
			};
			std::map<uint32_t, Node> nodes;
			auto trim = [](std::string_view text)
			{
				const auto first = text.find_first_not_of(" \t\r");
				return first == std::string_view::npos ? std::string_view{} : text.substr(first);
			};
			auto identifier = [](std::string_view text)
			{
				uint32_t value = 0;
				const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value, 16);
				if (text.size() != 8 || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() ||
					value == 0)
					throw std::invalid_argument("Invalid layout dock identifier");
				return value;
			};
			auto coordinate = [](std::string_view text, bool size)
			{
				int value = 0;
				const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
				if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() ||
					value < (size ? 0 : -32768) || value > 32767 || std::to_string(value) != text)
					throw std::invalid_argument("Invalid layout dock coordinate");
			};
			while (!ini.empty())
			{
				const auto end = ini.find('\n');
				auto line = trim(ini.substr(0, end));
				ini = end == std::string_view::npos ? std::string_view{} : ini.substr(end + 1);
				if (line.starts_with("DockNode"))
					line.remove_prefix(8);
				else if (line.starts_with("DockSpace"))
					line.remove_prefix(9);
				else
					continue;
				line = trim(line);
				uint32_t id = 0, parent = 0;
				bool split = false;
				bool position = false, size = false, sizeRef = false, window = false;
				int previous = -1;
				while (!line.empty())
				{
					const auto separator = line.find_first_of(" \t\r");
					const auto token = line.substr(0, separator);
					line = separator == std::string_view::npos ? std::string_view{} : trim(line.substr(separator));
					if (token.starts_with(";"))
						break;
					const auto equals = token.find('=');
					const auto key = token.substr(0, equals);
					constexpr std::array<std::string_view, 14> fields{"ID",
																	  "Parent",
																	  "Window",
																	  "Pos",
																	  "Size",
																	  "SizeRef",
																	  "Split",
																	  "NoResize",
																	  "CentralNode",
																	  "NoTabBar",
																	  "HiddenTabBar",
																	  "NoWindowMenuButton",
																	  "NoCloseButton",
																	  "Selected"};
					const auto found = std::find(fields.begin(), fields.end(), key);
					const auto rank = static_cast<int>(found - fields.begin());
					if (equals == std::string_view::npos || found == fields.end() || rank <= previous ||
						(previous == -1 && rank != 0))
						throw std::invalid_argument("Invalid layout dock field order");
					previous = rank;
					const auto value = token.substr(equals + 1);
					if (key == "ID" || key == "Parent" || key == "Window" || key == "Selected")
					{
						if (!value.starts_with("0x"))
							throw std::invalid_argument("Invalid layout dock hex field");
						const auto parsed = identifier(value.substr(2));
						if (key == "ID")
							id = parsed;
						if (key == "Parent")
							parent = parsed;
						if (key == "Window")
							window = true;
					}
					else if (key == "Pos" || key == "Size" || key == "SizeRef")
					{
						const auto comma = value.find(',');
						if (comma == std::string_view::npos)
							throw std::invalid_argument("Invalid layout dock vector");
						coordinate(value.substr(0, comma), key != "Pos");
						coordinate(value.substr(comma + 1), key != "Pos");
						position |= key == "Pos";
						size |= key == "Size";
						sizeRef |= key == "SizeRef";
					}
					else if (key == "Split")
					{
						if (value != "X" && value != "Y")
							throw std::invalid_argument("Invalid layout dock split");
						split = true;
					}
					else if (value != "1")
						throw std::invalid_argument("Invalid layout dock flag");
				}
				if (parent ? (!sizeRef || position || size || window) : (!position || !size || sizeRef))
					throw std::invalid_argument("Invalid layout dock geometry fields");
				if (!id || nodes.contains(id) || nodes.size() >= 256)
					throw std::invalid_argument("Invalid or excessive layout dock nodes");
				Node node{0, 0, split};
				if (parent)
				{
					auto found = nodes.find(parent);
					// ImGui writes parents before children. Enforcing that order also
					// rejects cycles/self-parenting before upstream graph construction.
					if (found == nodes.end() || found->second.Children >= 2 || found->second.Depth >= 31)
						throw std::invalid_argument("Invalid layout dock parent or depth");
					++found->second.Children;
					node.Depth = found->second.Depth + 1;
				}
				nodes.emplace(id, node);
			}
			for (const auto& [id, node] : nodes)
			{
				(void)id;
				if ((node.Children != 0 && node.Children != 2) || node.Split != (node.Children == 2))
					throw std::invalid_argument("Incomplete layout dock split tree");
			}
		}
		std::optional<std::string> Read(const std::filesystem::path& path)
		{
			std::error_code error;
			const auto status = std::filesystem::symlink_status(path, error);
			if (status.type() == std::filesystem::file_type::not_found)
				return {};
			if (error)
				throw std::filesystem::filesystem_error("Cannot inspect layout file", path, error);
			if (!std::filesystem::is_regular_file(status))
				throw std::invalid_argument("Layout must be a regular file");
			const auto size = std::filesystem::file_size(path);
			if (size > s_MaxBytes)
				throw std::invalid_argument("Layout exceeds 256 KiB");
			std::ifstream input(path, std::ios::binary);
			std::string text(static_cast<size_t>(size), '\0');
			if (!input || !input.read(text.data(), static_cast<std::streamsize>(size)) ||
				input.peek() != std::char_traits<char>::eof())
				throw std::runtime_error("Cannot read a stable layout file");
			return text;
		}
	}
	EditorLayout::EditorLayout(const std::filesystem::path& file)
	{
		if (file.empty() || file.native().find('\0') != std::filesystem::path::string_type::npos)
			throw std::invalid_argument("Invalid editor layout path");
		m_File = std::filesystem::absolute(file).lexically_normal();
	}
	void EditorLayout::Load()
	{
		if (!ImGui::GetCurrentContext() || ImGui::GetFrameCount() != 0 || m_Context)
			throw std::logic_error("Load layout once before the first GUI frame");
		auto original = Read(m_File);
		EditorAppearance appearance;
		if (original)
		{
			const auto document = Detail::ParseJsonDocument(*original, s_MaxBytes);
			if (!document.is_object() || document.value("format", "") != "aster.editor.layout" ||
				!document.contains("version") || !document["version"].is_number_integer() ||
				!((document["version"] == 1 && document.size() == 4) ||
				  (document["version"] == 2 && document.size() == 5 && document.contains("appearance"))) ||
				!document.contains("imguiVersion") || !document["imguiVersion"].is_number_integer() ||
				document["imguiVersion"] != IMGUI_VERSION_NUM || !document.contains("ini") ||
				!document["ini"].is_string())
				throw std::invalid_argument("Unsupported editor layout format or ImGui version");
			if (document["version"] == 2)
			{
				const auto& values = document["appearance"];
				if (!values.is_object() || values.size() != 7 || !values.contains("scale") ||
					!values["scale"].is_number())
					throw std::invalid_argument("Invalid editor appearance preferences");
				for (const char* field : {"hierarchy", "inspector", "viewport", "assets", "diagnostics", "project"})
					if (!values.contains(field) || !values[field].is_boolean())
						throw std::invalid_argument("Invalid editor panel visibility");
				appearance.Scale = values["scale"].get<float>();
				appearance.Hierarchy = values["hierarchy"].get<bool>();
				appearance.Inspector = values["inspector"].get<bool>();
				appearance.Viewport = values["viewport"].get<bool>();
				appearance.Assets = values["assets"].get<bool>();
				appearance.Diagnostics = values["diagnostics"].get<bool>();
				appearance.Project = values["project"].get<bool>();
				ValidateEditorAppearance(appearance);
			}
			const auto& ini = document["ini"].get_ref<const std::string&>();
			if (ini.size() > s_MaxBytes / 2 || ini.find('\0') != std::string::npos)
				throw std::invalid_argument("Invalid editor layout data");
			ValidateDocking(ini);
			if (!ini.empty())
				ImGui::LoadIniSettingsFromMemory(ini.data(), ini.size());
		}
		m_Original = std::move(original);
		m_Appearance = appearance;
		m_Context = ImGui::GetCurrentContext();
	}
	void EditorLayout::SetAppearance(const EditorAppearance& appearance)
	{
		ValidateEditorAppearance(appearance);
		if (!m_Context || m_Context != ImGui::GetCurrentContext())
			throw std::logic_error("Editor appearance requires its loaded, live GUI context");
		if (m_Appearance != appearance)
		{
			m_Appearance = appearance;
			ImGui::GetIO().WantSaveIniSettings = true;
		}
	}
	void EditorLayout::Save()
	{
		if (!m_Context || m_Context != ImGui::GetCurrentContext())
			throw std::logic_error("Save layout requires its loaded, live GUI context");
		size_t size = 0;
		const char* data = ImGui::SaveIniSettingsToMemory(&size);
		if (!data || size > s_MaxBytes / 2)
			throw std::invalid_argument("Editor layout data exceeds its limit");
		ValidateDocking(std::string_view(data, size));
		auto text = nlohmann::json{{"format", "aster.editor.layout"},
								   {"version", 2},
								   {"imguiVersion", IMGUI_VERSION_NUM},
								   {"ini", std::string(data, size)},
								   {"appearance",
									{{"scale", m_Appearance.Scale},
									 {"hierarchy", m_Appearance.Hierarchy},
									 {"inspector", m_Appearance.Inspector},
									 {"viewport", m_Appearance.Viewport},
									 {"assets", m_Appearance.Assets},
									 {"diagnostics", m_Appearance.Diagnostics},
									 {"project", m_Appearance.Project}}}}
						.dump();
		if (text.size() > s_MaxBytes)
			throw std::invalid_argument("Serialized layout exceeds 256 KiB");
		auto validate = [&]
		{
			if (Read(m_File) != m_Original)
				throw std::runtime_error("Layout changed externally; restart the editor before saving preferences");
		};
		validate();
		if (m_Original && text == *m_Original)
		{
			ImGui::GetIO().WantSaveIniSettings = false;
			return;
		}
		const auto directory = m_File.parent_path() / (".aster-layout-" + UUID::Generate().ToString());
		const auto temporary = directory / "layout.tmp";
		struct Cleanup
		{
			std::filesystem::path Directory, File;
			bool Owned = false;
			~Cleanup()
			{
				if (!Owned)
					return;
				try
				{
					std::error_code ignored;
					std::filesystem::remove(File, ignored);
					std::filesystem::remove(Directory, ignored);
				}
				catch (...)
				{
				}
			}
		} cleanup{directory, temporary};
		if (!std::filesystem::create_directory(directory))
			throw std::runtime_error("Cannot reserve layout save directory");
		cleanup.Owned = true;
		std::ofstream output(temporary, std::ios::binary);
		output.write(text.data(), static_cast<std::streamsize>(text.size()));
		output.close();
		if (!output)
			throw std::runtime_error("Cannot write editor layout");
#ifdef _WIN32
		for (unsigned attempt = 0;; ++attempt)
		{
			validate();
			const bool saved =
				m_Original ? ReplaceFileW(m_File.c_str(), temporary.c_str(), nullptr, 0, nullptr, nullptr) != FALSE
						   : MoveFileW(temporary.c_str(), m_File.c_str()) != FALSE;
			if (saved)
				break;
			const auto failure = GetLastError();
			if (attempt == 7 || (failure != ERROR_SHARING_VIOLATION && failure != ERROR_UNABLE_TO_REMOVE_REPLACED))
				throw std::system_error(static_cast<int>(failure), std::system_category(),
										"Cannot publish editor layout");
			std::this_thread::sleep_for(std::chrono::milliseconds(std::min(10u << attempt, 100u)));
		}
#else
		std::filesystem::permissions(temporary,
									 std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
		validate();
		if (m_Original)
			std::filesystem::rename(temporary, m_File);
		else
			std::filesystem::create_hard_link(temporary, m_File);
#endif
		m_Original = std::move(text);
		ImGui::GetIO().WantSaveIniSettings = false;
	}
}
