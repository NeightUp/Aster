#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace Aster
{
	// Host-owned namespace. Scripts only supply a record key, never a path.
	class GameStorage
	{
	public:
		static constexpr size_t MaxBytes = 16384;
		GameStorage(std::filesystem::path dataRoot, std::string_view game);
		static std::filesystem::path UserDataRoot();
		std::optional<std::string> Read(std::string_view key) const;
		void Write(std::string_view key, std::string_view data) const;

	private:
		std::filesystem::path Record(std::string_view key, bool create) const;
		std::filesystem::path m_Root;
		std::filesystem::path m_Namespace;
	};
}
