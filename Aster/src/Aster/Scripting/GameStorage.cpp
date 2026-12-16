#include "Aster/Scripting/GameStorage.h"
#include "Aster/Core/UUID.h"
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace Aster
{
	namespace
	{
		namespace FS = std::filesystem;

		void CheckEntry(const FS::path& path, bool directory)
		{
			const auto status = FS::symlink_status(path);
			if (status.type() == FS::file_type::not_found)
				return;
#ifdef _WIN32
			const auto attributes = GetFileAttributesW(path.c_str());
			if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT))
				throw std::runtime_error("unsafe storage entry");
#endif
			if (directory ? !FS::is_directory(status) : !FS::is_regular_file(status))
				throw std::runtime_error("unsafe storage entry");
		}

		struct TemporaryRecord
		{
			FS::path Directory;
			~TemporaryRecord()
			{
				std::error_code ignored;
				FS::remove(Directory / "record", ignored);
				FS::remove(Directory, ignored);
			}
		};
	}

	GameStorage::GameStorage(std::filesystem::path dataRoot, std::string_view game) : m_Root(std::move(dataRoot))
	{
		if (!m_Root.is_absolute() || game.empty() || game.size() > 272)
			throw std::invalid_argument("invalid storage root or game identity");
		constexpr std::string_view digits = "0123456789abcdef";
		std::string segment;
		for (char value : game)
		{
			const auto byte = static_cast<unsigned char>(value);
			if (segment.size() == 160)
			{
				m_Namespace /= "prefix-" + segment;
				segment.clear();
			}
			segment += digits[byte >> 4];
			segment += digits[byte & 15];
		}
		m_Namespace /= "game-" + segment;
	}

	std::filesystem::path GameStorage::UserDataRoot()
	{
#ifdef _WIN32
		wchar_t buffer[32768];
		const auto size = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer, 32768);
		if (size && size < 32768)
			return FS::path(buffer) / "Aster" / "GameData";
#else
#ifndef __APPLE__
		if (const auto* data = std::getenv("XDG_DATA_HOME"); data && FS::path(data).is_absolute())
			return FS::path(data) / "Aster" / "GameData";
#endif
		if (const auto* home = std::getenv("HOME"); home && FS::path(home).is_absolute())
#ifdef __APPLE__
			return FS::path(home) / "Library" / "Application Support" / "Aster" / "GameData";
#else
			return FS::path(home) / ".local" / "share" / "Aster" / "GameData";
#endif
#endif
		return {};
	}

	std::filesystem::path GameStorage::Record(std::string_view key, bool create) const
	{
		if (key.empty() || key.size() > 32 ||
			key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != key.npos)
			throw std::invalid_argument("invalid storage key");
		auto parent = m_Root.root_path();
		for (const auto& part : (m_Root / m_Namespace).relative_path())
		{
			if (part == "." || part == "..")
				throw std::invalid_argument("invalid storage root");
			parent /= part;
			CheckEntry(parent, true);
			if (create)
				FS::create_directory(parent);
		}
		auto path = parent / ("record-" + std::string(key) + ".dat");
		CheckEntry(path, false);
		return path;
	}

	std::optional<std::string> GameStorage::Read(std::string_view key) const
	{
		const auto path = Record(key, false);
		if (!FS::exists(path))
			return std::nullopt;
		std::ifstream input(path, std::ios::binary);
		std::string result(MaxBytes + 1, '\0');
		input.read(result.data(), static_cast<std::streamsize>(result.size()));
		if (!input.eof() || input.bad() || input.gcount() > static_cast<std::streamsize>(MaxBytes))
			throw std::runtime_error("cannot read storage record");
		result.resize(static_cast<size_t>(input.gcount()));
		return result;
	}

	void GameStorage::Write(std::string_view key, std::string_view data) const
	{
		if (data.size() > MaxBytes)
			throw std::invalid_argument("storage record exceeds limit");
		const auto path = Record(key, true);
		if (!FS::exists(path))
		{
			size_t records = 0;
			for (const auto& entry : FS::directory_iterator(path.parent_path()))
				if (entry.path().filename().string().starts_with("record-") && ++records >= 32)
					throw std::runtime_error("storage namespace is full");
		}
		auto staging = path.parent_path() / ("pending-" + UUID::Generate().ToString());
		if (!FS::create_directory(staging))
			throw std::runtime_error("cannot stage storage record");
		TemporaryRecord temporary{std::move(staging)};
		const auto file = temporary.Directory / "record";
		std::ofstream output(file, std::ios::binary | std::ios::trunc);
		output.write(data.data(), static_cast<std::streamsize>(data.size()));
		output.close();
		if (!output)
			throw std::runtime_error("cannot write storage record");
#ifdef _WIN32
		if (!MoveFileExW(file.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
			throw std::runtime_error("cannot replace storage record");
#else
		FS::rename(file, path);
#endif
	}
}
