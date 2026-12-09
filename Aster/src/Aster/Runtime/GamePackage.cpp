#include "Aster/Runtime/GamePackage.h"
#include "Aster/Assets/AssetPath.h"
#include "Aster/Core/JsonDocument.h"
#include <fstream>

namespace Aster
{
	GamePackage LoadGamePackage(const std::filesystem::path& root)
	{
		const auto canonicalRoot = std::filesystem::canonical(root);
		const auto file = ResolveAssetPath(canonicalRoot, "AsterGame.json");
		const auto size = std::filesystem::file_size(file);
		if (size > 65536)
			throw std::invalid_argument("Game metadata exceeds 64 KiB");
		std::ifstream input(file, std::ios::binary);
		std::string bytes(static_cast<size_t>(size), '\0');
		if (!input || !input.read(bytes.data(), static_cast<std::streamsize>(size)) ||
			input.peek() != std::char_traits<char>::eof())
			throw std::runtime_error("Game metadata changed or could not be read");
		const auto packet = Detail::ParseJsonDocument(bytes, 65536);
		if (!packet.is_object() || packet.size() != 4 || !packet.contains("format") ||
			packet["format"] != "aster.game" || !packet.contains("version") || !packet["version"].is_number_integer() ||
			packet["version"] != 1 || !packet.contains("name") || !packet["name"].is_string() ||
			packet["name"].get<std::string>().empty() || packet["name"].get<std::string>().size() > 256 ||
			!packet.contains("startScene") || !packet["startScene"].is_string())
			throw std::invalid_argument("Expected version-1 aster.game metadata with name and startScene");
		const auto content = std::filesystem::canonical(canonicalRoot / "Content");
		const auto relative = content.lexically_relative(canonicalRoot);
		if (!std::filesystem::is_directory(content) || content == canonicalRoot || relative.empty() ||
			relative.is_absolute() || *relative.begin() == "..")
			throw std::invalid_argument("Game content must remain inside its package");
		GamePackage package;
		package.Name = packet["name"].get<std::string>();
		for (char character : package.Name)
			if (static_cast<unsigned char>(character) < 32 || character == 127)
				throw std::invalid_argument("Game name contains control characters");
		package.AssetRoot = content;
		package.SceneFile = ResolveAssetPath(content, packet["startScene"].get<std::string>());
		return package;
	}
}
