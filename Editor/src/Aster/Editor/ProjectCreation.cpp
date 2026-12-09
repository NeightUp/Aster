#include "Aster/Editor/ProjectDocument.h"
#include "Aster/Scene/CameraComponent.h"
#include "Aster/Scene/TransformComponent.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <nlohmann/json.hpp>
#include <system_error>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace Aster
{

	namespace
	{
		// Exclusive creation avoids replacing a path even if another writer races
		// directory initialization. Remove only this operation's files on failure.
		void WriteNewText(const std::filesystem::path& path, std::string_view bytes)
		{
#ifdef _WIN32
			auto file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW,
									FILE_ATTRIBUTE_NORMAL, nullptr);
			if (file == INVALID_HANDLE_VALUE)
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
										"Cannot create project file");
#else
			int file = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
			if (file < 0)
				throw std::system_error(errno, std::generic_category(), "Cannot create project file");
#endif
			struct FileOwner
			{
				const std::filesystem::path& Path;
				decltype(file) Handle;
				bool Keep = false;
				FileOwner(const std::filesystem::path& filePath, decltype(file) handle) noexcept
					: Path(filePath), Handle(handle)
				{
				}
				FileOwner(const FileOwner&) = delete;
				FileOwner& operator=(const FileOwner&) = delete;
				~FileOwner()
				{
#ifdef _WIN32
					if (Handle != INVALID_HANDLE_VALUE)
						CloseHandle(Handle);
#else
					if (Handle >= 0)
						close(Handle);
#endif
					if (!Keep)
					{
						std::error_code ignored;
						std::filesystem::remove(Path, ignored);
					}
				}
			} owner{path, file};
			while (!bytes.empty())
			{
				const auto chunk = std::min(bytes.size(), size_t{1024 * 1024});
#ifdef _WIN32
				DWORD written = 0;
				if (!WriteFile(owner.Handle, bytes.data(), static_cast<DWORD>(chunk), &written, nullptr))
					throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
											"Cannot write project file");
#else
				const auto written = write(owner.Handle, bytes.data(), chunk);
				if (written < 0)
				{
					if (errno == EINTR)
						continue;
					throw std::system_error(errno, std::generic_category(), "Cannot write project file");
				}
#endif
				if (written == 0)
					throw std::runtime_error("Project file write made no progress");
				bytes.remove_prefix(static_cast<size_t>(written));
			}
#ifdef _WIN32
			const auto closed = CloseHandle(owner.Handle);
			owner.Handle = INVALID_HANDLE_VALUE;
			if (!closed)
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(),
										"Cannot close project file");
#else
			const auto closed = close(owner.Handle);
			owner.Handle = -1;
			if (closed != 0)
				throw std::system_error(errno, std::generic_category(), "Cannot close project file");
#endif
			owner.Keep = true;
		}
	}

	void ProjectDocument::Create(const std::filesystem::path& directory, std::string_view name, bool discardChanges)
	{
		if (m_Document.IsTransactionActive())
			throw std::logic_error("Finish the scene transaction before creating a project");
		if (IsModified() && !discardChanges)
			throw std::logic_error("Save or explicitly discard changes before creating a project");
		if (directory.empty() || name.empty() || name.size() > 256)
			throw std::invalid_argument("A new project requires a directory and a name of at most 256 UTF-8 bytes");
		for (char character : name)
			if (static_cast<unsigned char>(character) < 32 || character == 127)
				throw std::invalid_argument("Project name cannot contain control characters");
		const auto absolute = std::filesystem::absolute(directory).lexically_normal();
		const auto root = std::filesystem::canonical(absolute.parent_path()) / absolute.filename();
		const std::array<std::filesystem::path, 3> files{root / "Main.aster.json", root / "Game.asterexport",
														 root / "Game.asterproject"};
		Scene initial;
		auto camera = initial.CreateEntity("Camera");
		initial.AddComponent<CameraComponent>(camera);
		initial.AddComponent<TransformComponent>(camera).Position = {0, 0, 5};
		SceneDocument document;
		document.Load(SceneSerializer::Serialize(initial));
		const std::array<std::string, 3> content{
			document.Save(),
			nlohmann::json{{"format", "aster.export"},
						   {"version", 1},
						   {"assets", nlohmann::json::array()},
						   {"scenes", nlohmann::json::array()}}
				.dump(2),
			nlohmann::json{
				{"format", "aster.project"}, {"version", 1}, {"name", name}, {"startScene", "Main.aster.json"}}
				.dump(2)};
		struct Cleanup
		{
			const std::filesystem::path& Root;
			const std::array<std::filesystem::path, 3>& Files;
			size_t Written = 0;
			bool Active = false;
			~Cleanup()
			{
				if (!Active)
					return;
				std::error_code ignored;
				while (Written)
					std::filesystem::remove(Files[--Written], ignored);
				std::filesystem::remove(Root, ignored); // Never recursively remove unexpected files.
			}
		} cleanup{root, files};
		if (!std::filesystem::create_directory(root))
			throw std::runtime_error("Project directory already exists");
		cleanup.Active = true;
		for (size_t index = 0; index < files.size(); ++index)
		{
			WriteNewText(files[index], content[index]);
			++cleanup.Written;
		}
		Open(files.back());
		cleanup.Active = false;
	}

}
