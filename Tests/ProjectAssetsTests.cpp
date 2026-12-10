#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Editor/ProjectAssets.h"
#include "Aster/Editor/ProjectDocument.h"
#include <cerrno>
#include <fstream>
#include <iostream>
#include <source_location>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Project assets check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected asset browsing rejection");
	}
	void Write(const std::filesystem::path& file, std::string_view text)
	{
		std::ofstream output(file, std::ios::binary);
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
		const auto scratch =
			std::filesystem::absolute(Aster::PathFromUTF8(arguments[1])) / Aster::UUID::Generate().ToString();
		std::filesystem::create_directories(scratch);
		Aster::ProjectDocument project;
		Reject([&] { Aster::ListProjectAssets(project); });
		project.Create(scratch / Aster::PathFromUTF8("Game-\xE4\xB8\xAD\xE6\x96\x87"), "Browse test");
		const auto root = project.GetRoot();
		const auto baseline = project.GetDocument().Save();
		const auto revision = project.GetDocument().GetRevision();
		std::filesystem::create_directory(root / "Assets");
		std::filesystem::create_directory(root / "Empty");
		Write(root / "Z.bin", "abc");
		const std::string unicode = "Assets/\xE4\xB8\xAD\xE6\x96\x87##file.lua";
		Write(root / Aster::PathFromUTF8(unicode), "return {}");
		const auto listing = Aster::ListProjectAssets(project);
		Check(listing.Directory.empty() && listing.Entries.size() == 6 && listing.Skipped == 0);
		Check(listing.Entries[0].Path == "Assets" && listing.Entries[0].Directory && listing.Entries[0].Bytes == 0);
		Check(listing.Entries[1].Path == "Empty" && listing.Entries[1].Directory);
		Check(listing.Entries.back().Path == "Z.bin" && listing.Entries.back().Bytes == 3);
		const auto assets = Aster::ListProjectAssets(project, "Assets");
		Check(assets.Directory == "Assets" && assets.Entries.size() == 1 && assets.Entries[0].Path == unicode &&
			  !assets.Entries[0].Directory && assets.Entries[0].Bytes == 9);
		Check(Aster::ListProjectAssets(project, "Empty").Entries.empty());
		for (const auto& invalid : {"../", "/", ".", "Assets/..", "Assets//child", "Assets\\child", "Missing", "Z.bin"})
			Reject([&] { Aster::ListProjectAssets(project, invalid); });
		Reject([&] { Aster::ListProjectAssets(project, std::string("Assets") + '\0'); });
#ifndef _WIN32
		std::filesystem::create_directory_symlink(scratch, root / "Escape");
		std::filesystem::create_directory_symlink(root / "Assets", root / "Internal");
		std::filesystem::create_symlink(root / "Z.bin", root / "FileLink");
		Write(root / "Bad:Name", "not portable");
		size_t expectedSkipped = 4;
		const auto invalidName = root / std::filesystem::path(std::string("Invalid-") + static_cast<char>(0xff));
		errno = 0;
		std::ofstream invalidOutput(invalidName, std::ios::binary);
		if (invalidOutput)
		{
			invalidOutput << "invalid UTF-8";
			invalidOutput.close();
			Check(static_cast<bool>(invalidOutput));
			++expectedSkipped;
		}
		else
			// APFS rejects malformed UTF-8 at creation, before a browser can list it.
			Check(errno == EILSEQ || errno == EINVAL);
		const auto skipped = Aster::ListProjectAssets(project);
		Check(skipped.Skipped == expectedSkipped && skipped.Entries.size() == 6);
		Reject([&] { Aster::ListProjectAssets(project, "Escape"); });
		Reject([&] { Aster::ListProjectAssets(project, "Internal"); });
#endif
		std::filesystem::create_directory(root / "Large");
		for (unsigned index = 0; index < 1024; ++index)
			Write(root / "Large" / (std::to_string(index) + ".bin"), "");
		Check(Aster::ListProjectAssets(project, "Large").Entries.size() == 1024);
		Write(root / "Large" / "Extra.bin", "");
		Reject([&] { Aster::ListProjectAssets(project, "Large"); });
		Check(project.GetDocument().Save() == baseline && project.GetDocument().GetRevision() == revision &&
			  !project.IsModified() && !project.GetDocument().CanUndo());
		std::cout << "Project asset navigation, native paths, bounds and unchanged document passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
