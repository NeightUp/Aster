#include "Aster/Core/Path.h"
#include "Aster/Core/UUID.h"
#include "Aster/Editor/RecentProjects.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>
#include <stdexcept>

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Recent projects check failed at line " + std::to_string(location.line()));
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
		throw std::runtime_error("Expected recent projects rejection");
	}
	void Write(const std::filesystem::path& file, std::string_view text)
	{
		std::ofstream output(file, std::ios::binary);
		output << text;
		output.close();
		Check(static_cast<bool>(output));
	}
	std::string Read(const std::filesystem::path& file)
	{
		std::ifstream input(file, std::ios::binary);
		Check(static_cast<bool>(input));
		return {std::istreambuf_iterator<char>(input), {}};
	}
	struct Directory
	{
		std::filesystem::path Path =
			std::filesystem::current_path() / ("recent-tests-" + Aster::UUID::Generate().ToString());
		Directory()
		{
			Check(std::filesystem::create_directory(Path));
		}
		~Directory()
		{
			std::error_code ignored;
			std::filesystem::remove_all(Path, ignored);
		}
	};
}

int main()
{
	try
	{
		Directory directory;
		const auto file = directory.Path / "recent.json";
		Aster::RecentProjects projects(file);
		Reject([&] { projects.Save(); });
		projects.Load();
		Check(projects.GetProjects().empty());
		Reject([&] { projects.Load(); });
		std::vector<std::filesystem::path> paths;
		for (int index = 0; index < 15; ++index)
		{
			const auto path = directory.Path / Aster::PathFromUTF8("Project-\xC3\xA9-\xE4\xB8\xAD-" +
																   std::to_string(index) + ".asterproject");
			Write(path, "{}");
			paths.push_back(path);
			projects.Remember(path);
		}
		Check(projects.GetProjects().size() == 12 && projects.GetProjects().front() == paths.back());
		projects.Remember(paths[5].parent_path() / "." / paths[5].filename());
		Check(projects.GetProjects().size() == 12 && projects.GetProjects().front() == paths[5]);
#ifdef _WIN32
		auto upper = paths[5];
		upper.replace_filename(Aster::PathFromUTF8("PROJECT-\xC3\x89-\xE4\xB8\xAD-5.ASTERPROJECT"));
		projects.Remember(upper);
		Check(projects.GetProjects().size() == 12);
		projects.Remember(paths[5]);
#endif
		const auto before = projects.GetProjects();
		Reject([&] { projects.Remember(directory.Path / "missing.asterproject"); });
		Check(projects.GetProjects() == before);
		projects.Save();
		const auto saved = Read(file);
		projects.Save();
		Check(Read(file) == saved);
		Aster::RecentProjects roundTrip(file);
		roundTrip.Load();
		Check(roundTrip.GetProjects() == before);
		// Missing paths remain visible in recents; opening still uses project validation.
		Check(std::filesystem::remove(paths[5]));
		Aster::RecentProjects missing(file);
		missing.Load();
		Check(missing.GetProjects() == before);
		missing.Remove(paths[5]);
		missing.Save();
		Check(missing.GetProjects().size() == 11);
		const auto changed = Read(file);
		Reject([&] { roundTrip.Save(); });
		Check(Read(file) == changed);
		// Failed loads preserve the existing in-memory list and cannot publish.
		const auto invalidFile = directory.Path / "invalid.json";
		for (const std::string text :
			 {"[]", "{", "{\"format\":\"aster.editor.recent\",\"version\":2,\"projects\":[]}",
			  "{\"format\":\"aster.editor.recent\",\"version\":1,\"projects\":[\"relative.asterproject\"]}",
			  "{\"format\":\"aster.editor.recent\",\"version\":1,\"projects\":[1]}",
			  "{\"format\":\"aster.editor.recent\",\"version\":1,\"version\":1,\"projects\":[]}"})
		{
			Write(invalidFile, text);
			Aster::RecentProjects invalid(invalidFile);
			invalid.Remember(paths[14]);
			const auto original = invalid.GetProjects();
			Reject([&] { invalid.Load(); });
			Check(invalid.GetProjects() == original);
			Reject([&] { invalid.Save(); });
			Check(Read(invalidFile) == text);
		}
		auto entries = nlohmann::json::array();
		for (int index = 0; index < 13; ++index)
			entries.push_back(Aster::PathToUTF8(paths[14]));
		Write(invalidFile,
			  nlohmann::json{{"format", "aster.editor.recent"}, {"version", 1}, {"projects", entries}}.dump());
		Aster::RecentProjects tooMany(invalidFile);
		Reject([&] { tooMany.Load(); });
		entries.erase(entries.begin() + 2, entries.end());
		Write(invalidFile,
			  nlohmann::json{{"format", "aster.editor.recent"}, {"version", 1}, {"projects", entries}}.dump());
		Aster::RecentProjects duplicate(invalidFile);
		Reject([&] { duplicate.Load(); });
		Write(invalidFile, std::string(128 * 1024 + 1, ' '));
		Aster::RecentProjects oversized(invalidFile);
		Reject([&] { oversized.Load(); });
		Aster::RecentProjects wrongType(directory.Path);
		Reject([&] { wrongType.Load(); });
		const auto createdFile = directory.Path / "external.json";
		Aster::RecentProjects created(createdFile);
		created.Load();
		Write(createdFile, "external");
		Reject([&] { created.Save(); });
		Check(Read(createdFile) == "external");
		for (const auto& entry : std::filesystem::directory_iterator(directory.Path))
			Check(!entry.is_directory()); // Owned publication staging directories were cleaned.
		std::cout << "Recent projects preferences passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
