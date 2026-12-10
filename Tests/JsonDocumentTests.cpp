#include "Aster/Core/JsonDocument.h"
#include <iostream>
#include <source_location>

namespace
{
	void Check(bool condition, std::source_location location = std::source_location::current())
	{
		if (!condition)
			throw std::runtime_error("JSON document check failed at line " + std::to_string(location.line()));
	}
	void Reject(std::string_view text, size_t limit = 1024 * 1024)
	{
		try
		{
			(void)Aster::Detail::ParseJsonDocument(text, limit);
		}
		catch (const std::invalid_argument&)
		{
			return;
		}
		throw std::runtime_error("Expected invalid JSON rejection");
	}
}

int main()
{
	try
	{
		using Json = nlohmann::json;
		for (const auto* text : {"null", "true", "false", "0", "-123", "1.25", "\"value\"", "[]", "{}",
								 "{\"x\":[{\"x\":1},{\"x\":2}],\"y\":{\"x\":3}}",
								 "{\"x\":null,\"empty\":[],\"object\":{},\"b\":true,\"u\":18446744073709551615}"})
			Check(Aster::Detail::ParseJsonDocument(text, std::string_view(text).size()) == Json::parse(text));
		Check(Aster::Detail::ParseJsonDocument("\xEF\xBB\xBF{\"\xC3\xA9\":1}", 100)["\xC3\xA9"] == 1);
		for (const auto* text : {"", " ", "{", "[1,]", "{\"x\":1,}", "0 1", "[]garbage", "/*comment*/0", "NaN",
								 "Infinity", "1e400", "\"\xFF\"", "{\"x\":1,\"x\":2}", "{\"x\":1,\"\\u0078\":2}",
								 "[{\"x\":{},\"x\":[]}]", "{\"outer\":{\"x\":1,\"x\":2}}", "{\"x\":{\"y\":1},\"x\":2}"})
			Reject(text);
		Reject("{}", 1);
		Reject("{} ", 2);
		Check(Aster::Detail::ParseJsonDocument(std::string(64, '[') + "0" + std::string(64, ']'), 1024).is_array());
		Reject(std::string(65, '[') + "0" + std::string(65, ']'));
		// Empty containers have no child value at the next depth, matching the old callback bound.
		Check(Aster::Detail::ParseJsonDocument(std::string(65, '[') + std::string(65, ']'), 1024).is_array());
		Reject(std::string(66, '[') + std::string(66, ']'));
		std::string objects;
		for (int index = 0; index < 64; ++index)
			objects += "{\"x\":";
		Check(Aster::Detail::ParseJsonDocument(objects + "null" + std::string(64, '}'), 1024).is_object());
		Reject(objects + "{\"x\":null}" + std::string(64, '}'));
		// The pinned callback DOM parser scans the growing parent array at each
		// object end; this bounded workload must use the non-filtering DOM path.
		std::string large = "[";
		for (int index = 0; index < 20000; ++index)
		{
			if (index)
				large += ',';
			large += "{\"index\":" + std::to_string(index) + ",\"nested\":{\"same\":true}}";
		}
		large += ']';
		const auto parsed = Aster::Detail::ParseJsonDocument(large, large.size());
		Check(parsed.size() == 20000 && parsed.front()["index"] == 0 && parsed.back()["index"] == 19999);
		Check(parsed.back()["nested"]["same"] == true);
		std::cout << "Bounded JSON values, duplicate keys, syntax, depth and large object arrays passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
