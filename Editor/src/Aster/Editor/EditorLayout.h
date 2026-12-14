#pragma once
#include "Aster/Editor/EditorAppearance.h"
#include <filesystem>
#include <optional>
#include <string>
struct ImGuiContext;

namespace Aster
{
	// Main-thread preferences, separate from project/scene history. Load once after
	// context creation and before NewFrame; Save before that context is destroyed.
	// Native paths, bounded versioned data and external-edit detection. Publication
	// is atomic, but the validation/publication interval is not a filesystem lock.
	class EditorLayout
	{
	public:
		explicit EditorLayout(const std::filesystem::path& file);
		void Load();
		void Save();
		const EditorAppearance& GetAppearance() const
		{
			return m_Appearance;
		}
		void SetAppearance(const EditorAppearance& appearance);
		EditorLayout(const EditorLayout&) = delete;
		EditorLayout& operator=(const EditorLayout&) = delete;

	private:
		std::filesystem::path m_File;
		std::optional<std::string> m_Original;
		ImGuiContext* m_Context = nullptr; // Borrowed until the owning GUI session ends.
		EditorAppearance m_Appearance;
	};
}
