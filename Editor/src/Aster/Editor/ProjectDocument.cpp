#include "Aster/Editor/ProjectDocument.h"
#include "Aster/Assets/AssetPath.h"
#include "Aster/Core/JsonDocument.h"
#include "Aster/Core/UUID.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <functional>
#include <stdexcept>
#include <thread>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace Aster
{
	namespace
	{
		std::string ReadText(const std::filesystem::path& path, size_t limit)
		{
			std::ifstream stream(path, std::ios::binary | std::ios::ate);
			if (!stream)
				throw std::runtime_error("Cannot open project input: " + path.string());
			const auto size = stream.tellg();
			if (size < 0 || static_cast<uint64_t>(size) > limit)
				throw std::invalid_argument("Project input exceeds size limit");
			std::string bytes(static_cast<size_t>(size), '\0');
			stream.seekg(0);
			stream.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
			if (stream.gcount() != static_cast<std::streamsize>(bytes.size()) ||
				stream.peek() != std::char_traits<char>::eof() || stream.bad())
				throw std::runtime_error("Project input changed or could not be read completely");
			return bytes;
		}

		void ReplaceText(const std::filesystem::path& destination, std::string_view bytes,
						 const std::function<void()>& validate)
		{
			// A uniquely reserved directory avoids clobbering another writer's temp file.
			const auto directory = destination.parent_path() / (".aster-write-" + UUID::Generate().ToString());
			const auto temporary = directory / "scene.tmp";
			struct Cleanup
			{
				std::filesystem::path Directory;
				std::filesystem::path Temporary;
				bool Active = false;
				~Cleanup()
				{
					if (!Active)
						return;
					std::error_code ignored;
					std::filesystem::remove(Temporary, ignored);
					std::filesystem::remove(Directory, ignored);
				}
			} cleanup{directory, temporary};
			if (!std::filesystem::create_directory(directory))
				throw std::runtime_error("Cannot reserve scene save directory");
			cleanup.Active = true;
			std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
			stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
			stream.flush();
			if (!stream)
				throw std::runtime_error("Could not write scene save");
			stream.close();
			if (!stream)
				throw std::runtime_error("Could not close scene save");
#ifdef _WIN32
			for (unsigned int attempt = 0;; ++attempt)
			{
				validate();
				if (ReplaceFileW(destination.c_str(), temporary.c_str(), nullptr, 0, nullptr, nullptr))
					break;
				const auto failure = GetLastError();
				if (attempt == 7 || (failure != ERROR_SHARING_VIOLATION && failure != ERROR_UNABLE_TO_REMOVE_REPLACED))
					throw std::system_error(static_cast<int>(failure), std::system_category(),
											"Could not replace scene save");
				// File scanners may temporarily hold a new file without delete sharing.
				// Revalidate the external-edit precondition on every bounded retry.
				std::this_thread::sleep_for(std::chrono::milliseconds(std::min(10u << attempt, 100u)));
			}
#else
			validate();
			std::filesystem::permissions(temporary, std::filesystem::status(destination).permissions());
			std::filesystem::rename(temporary, destination);
#endif
		}
	}

	void ProjectDocument::Open(const std::filesystem::path& projectFile)
	{
		if (m_Document.IsTransactionActive())
			throw std::logic_error("Finish the scene transaction before opening a project");
		try
		{
			auto canonicalFile = std::filesystem::canonical(projectFile);
			if (!std::filesystem::is_regular_file(canonicalFile))
				throw std::invalid_argument("Project manifest must be a regular file");
			auto root = canonicalFile.parent_path();
			const auto manifest = Detail::ParseJsonDocument(ReadText(canonicalFile, 1024 * 1024), 1024 * 1024);
			if (!manifest.is_object() || manifest.size() != 4 || manifest.value("format", "") != "aster.project" ||
				!manifest.contains("version") || !manifest["version"].is_number_integer() || manifest["version"] != 1 ||
				!manifest.contains("name") || !manifest["name"].is_string() || !manifest.contains("startScene") ||
				!manifest["startScene"].is_string())
				throw std::invalid_argument("Expected a version-1 aster.project manifest");
			auto name = manifest["name"].get<std::string>();
			if (name.empty() || name.size() > 256 || name.find('\0') != std::string::npos)
				throw std::invalid_argument("Invalid project name");
			auto scenePath = manifest["startScene"].get<std::string>();
			auto sceneFile = ResolveAssetPath(root, scenePath);
			auto bytes = ReadText(sceneFile, SceneSerializer::MaxDocumentBytes);
			SceneDocument next;
			next.Load(bytes);
			auto snapshot = next.Save();
			m_Document = std::move(next);
			m_ProjectFile = std::move(canonicalFile);
			m_Root = std::move(root);
			m_SceneFile = std::move(sceneFile);
			m_Name = std::move(name);
			m_ScenePath = std::move(scenePath);
			m_OriginalBytes = std::move(bytes);
			m_SavedSnapshot = std::move(snapshot);
		}
		catch (const nlohmann::json::exception& error)
		{
			throw std::invalid_argument(std::string("Invalid project manifest: ") + error.what());
		}
	}

	bool ProjectDocument::IsModified() const
	{
		return m_Document.GetSnapshot() != m_SavedSnapshot;
	}

	std::filesystem::path ProjectDocument::ResolveAsset(std::string_view path) const
	{
		if (!IsOpen())
			throw std::logic_error("No project is open");
		return ResolveAssetPath(m_Root, path);
	}

	void ProjectDocument::SaveScene()
	{
		if (m_Document.IsTransactionActive())
			throw std::logic_error("Finish the scene transaction before saving");
		if (!IsOpen())
			throw std::logic_error("No project is open");
		auto validate = [&]
		{
			if (ResolveAsset(m_ScenePath) != m_SceneFile ||
				ReadText(m_SceneFile, SceneSerializer::MaxDocumentBytes) != m_OriginalBytes)
				throw std::runtime_error("Scene changed externally; reopen the project before saving");
		};
		validate();
		auto bytes = m_Document.Save();
		auto snapshot = bytes;
		ReplaceText(m_SceneFile, bytes, validate);
		m_OriginalBytes = std::move(bytes);
		m_SavedSnapshot = std::move(snapshot);
	}
}
