#include "Aster/Assets/AssetPath.h"
#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Core/UUID.h"
#include "Aster/Runtime/GamePackage.h"
#include "Aster/Runtime/RuntimeLayout.h"
#include <fstream>
#include <iostream>
#include <source_location>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("Runtime layout check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected runtime layout rejection");
	}
	void Write(const std::filesystem::path& path, std::string_view text)
	{
		std::ofstream output(path, std::ios::binary);
		output << text;
		output.close();
		Check(static_cast<bool>(output));
	}
}

int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		Check(arguments.size() == 2);
		const auto root =
			std::filesystem::absolute(Aster::PathFromUTF8(arguments[1])) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(root / "Flat");
		const auto flat = root / "Flat" / "Runtime";
		Write(flat, "opaque executable fixture; never executed");
		const auto flatLayout = Aster::ResolveRuntimeLayout(flat);
		Check(!flatLayout.ApplicationBundle &&
			  flatLayout.PackageRoot == std::filesystem::canonical(flat.parent_path()) &&
			  flatLayout.NativeLibraryRoot == flatLayout.PackageRoot);
		Reject([&] { Aster::ResolveRuntimeLayout("Runtime"); });
		Reject([&] { Aster::ResolveRuntimeLayout(root / "Missing"); });
		Reject([&] { Aster::ResolveRuntimeLayout(root); });
		const auto contents = root / Aster::PathFromUTF8("Game-\xE4\xB8\xAD\xE6\x96\x87.app") / "Contents";
		const auto executable = contents / "MacOS" / "Runtime";
		const auto resources = contents / "Resources", frameworks = contents / "Frameworks";
		std::filesystem::create_directories(executable.parent_path());
		std::filesystem::create_directory(resources);
		std::filesystem::create_directory(frameworks);
		Write(executable, "opaque application fixture; never executed");
		Reject([&] { Aster::ResolveRuntimeLayout(executable); }); // Info.plist is required.
		Write(contents / "Info.plist", "<plist/>");				  // Layout inspection does not parse plist data.
		const auto layout = Aster::ResolveRuntimeLayout(executable);
		Check(layout.ApplicationBundle && layout.PackageRoot == std::filesystem::canonical(resources) &&
			  layout.NativeLibraryRoot == std::filesystem::canonical(frameworks));
		Reject([&] { Aster::LoadGamePackage(layout.PackageRoot); });
		std::filesystem::create_directory(resources / "Content");
		Write(resources / "Content" / "Main.json", "{\"format\":\"aster.scene\",\"version\":1,\"entities\":[]}");
		Write(resources / "AsterGame.json",
			  "{\"format\":\"aster.game\",\"version\":1,\"name\":\"Bundle game\",\"startScene\":\"Main.json\"}");
		const auto game = Aster::LoadGamePackage(layout.PackageRoot);
		Check(game.Name == "Bundle game" &&
			  game.SceneFile == std::filesystem::canonical(resources / "Content" / "Main.json"));
		Reject([&] { Aster::ResolveAssetPath(layout.NativeLibraryRoot, "libMoltenVK.dylib"); });
		Write(frameworks / "libMoltenVK.dylib", "opaque library fixture; never loaded");
		Check(Aster::ResolveAssetPath(layout.NativeLibraryRoot, "libMoltenVK.dylib").parent_path() ==
			  layout.NativeLibraryRoot);
		for (const char* name : {"Resources", "Frameworks"})
		{
			const auto directory = contents / name;
			const auto stored = contents / (std::string("Stored-") + name);
			std::filesystem::rename(directory, stored);
			Reject([&] { Aster::ResolveRuntimeLayout(executable); });
			Write(directory, "not a directory");
			Reject([&] { Aster::ResolveRuntimeLayout(executable); });
			std::filesystem::remove(directory);
			std::filesystem::rename(stored, directory);
		}
#ifndef _WIN32
		const auto outside = root / "Outside";
		std::filesystem::create_directory(outside);
		for (const char* name : {"Resources", "Frameworks"})
		{
			const auto directory = contents / name;
			const auto stored = contents / (std::string("Stored-") + name);
			std::filesystem::rename(directory, stored);
			for (const auto& target : {outside, contents})
			{
				std::filesystem::create_directory_symlink(target, directory);
				Reject([&] { Aster::ResolveRuntimeLayout(executable); });
				std::filesystem::remove(directory);
			}
			std::filesystem::rename(stored, directory);
		}
		Write(outside / "Info.plist", "outside");
		std::filesystem::remove(contents / "Info.plist");
		std::filesystem::create_symlink(outside / "Info.plist", contents / "Info.plist");
		Reject([&] { Aster::ResolveRuntimeLayout(executable); });
		std::filesystem::remove(contents / "Info.plist");
		Write(contents / "Info.plist", "<plist/>");
		Write(outside / "libMoltenVK.dylib", "outside");
		std::filesystem::remove(frameworks / "libMoltenVK.dylib");
		std::filesystem::create_symlink(outside / "libMoltenVK.dylib", frameworks / "libMoltenVK.dylib");
		Reject([&] { Aster::ResolveAssetPath(layout.NativeLibraryRoot, "libMoltenVK.dylib"); });
#endif
		const auto legacy = root / "NotBundle" / "Contents" / "MacOS" / "Runtime";
		std::filesystem::create_directories(legacy.parent_path());
		Write(legacy, "opaque flat fixture");
		Check(!Aster::ResolveRuntimeLayout(legacy).ApplicationBundle);
		std::cout << "Flat/application runtime roots, strict directories, confined metadata/libraries and owned paths "
					 "passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
