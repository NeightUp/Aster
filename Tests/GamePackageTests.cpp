#include "Aster/Core/ExecutablePath.h"
#include "Aster/Core/UUID.h"
#include "Aster/Runtime/GamePackage.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>

namespace
{
	using Json = nlohmann::json;
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Game package check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected game metadata rejection");
	}
	void Write(const std::filesystem::path& path, std::string_view bytes)
	{
		std::ofstream output(path, std::ios::binary);
		output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
		output.close();
		Check(static_cast<bool>(output));
	}
}
int main(int argc, char** argv)
{
	try
	{
		if (argc != 2)
			throw std::invalid_argument("Expected scratch root");
		const auto root = std::filesystem::absolute(argv[1]) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root / "Content" / "Scenes");
		Write(root / "Content" / "Scenes" / "Main.aster.json",
			  "{\"format\":\"aster.scene\",\"version\":1,\"entities\":[]}");
		const auto executable = Aster::GetExecutablePath();
		Check(executable.is_absolute() && std::filesystem::is_regular_file(executable));
		struct RestoreDirectory
		{
			std::filesystem::path Previous = std::filesystem::current_path();
			~RestoreDirectory()
			{
				std::error_code ignored;
				std::filesystem::current_path(Previous, ignored);
			}
		} restore;
		std::filesystem::current_path(root);
		Check(Aster::GetExecutablePath() == executable);
		const Json metadata = {{"format", "aster.game"},
							   {"version", 1},
							   {"name", "Packaged game"},
							   {"startScene", "Scenes/Main.aster.json"}};
		Reject([&] { Aster::LoadGamePackage(root); });
		Write(root / "AsterGame.json", metadata.dump());
		const auto game = Aster::LoadGamePackage(root);
		Check(game.Name == "Packaged game" && game.AssetRoot == std::filesystem::canonical(root / "Content") &&
			  game.SceneFile == std::filesystem::canonical(root / "Content" / "Scenes" / "Main.aster.json"));
		for (const char* value : {"../Escape.aster.json", "Missing.aster.json", "/absolute.json"})
		{
			auto invalid = metadata;
			invalid["startScene"] = value;
			Write(root / "AsterGame.json", invalid.dump());
			Reject([&] { Aster::LoadGamePackage(root); });
		}
		for (const auto& name : {Json(""), Json(42), Json("Bad\nName")})
		{
			auto invalid = metadata;
			invalid["name"] = name;
			Write(root / "AsterGame.json", invalid.dump());
			Reject([&] { Aster::LoadGamePackage(root); });
		}
		for (const auto& version : {Json(2), Json(1.0), Json(true)})
		{
			auto invalid = metadata;
			invalid["version"] = version;
			Write(root / "AsterGame.json", invalid.dump());
			Reject([&] { Aster::LoadGamePackage(root); });
		}
		for (const char* bytes : {"{}", "[]",
								  "{\"format\":\"aster.game\",\"format\":\"aster.game\",\"version\":1,\"name\":"
								  "\"Game\",\"startScene\":\"Scenes/Main.aster.json\"}"})
		{
			Write(root / "AsterGame.json", bytes);
			Reject([&] { Aster::LoadGamePackage(root); });
		}
		Write(root / "AsterGame.json", std::string(65537, ' '));
		Reject([&] { Aster::LoadGamePackage(root); });
		Write(root / "AsterGame.json", metadata.dump());
#ifndef _WIN32
		const auto outside = root.parent_path() / Aster::UUID::Generate().ToString();
		std::filesystem::create_directory(outside);
		std::filesystem::rename(root / "Content", root / "StoredContent");
		std::filesystem::create_directory_symlink(outside, root / "Content");
		Reject([&] { Aster::LoadGamePackage(root); });
		std::filesystem::remove(root / "Content");
		std::filesystem::rename(root / "StoredContent", root / "Content");
#endif
		Check(Aster::LoadGamePackage(root).Name == game.Name);
		std::cout << "Native executable lookup, package roots, nested scenes, strict metadata and bounds passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
