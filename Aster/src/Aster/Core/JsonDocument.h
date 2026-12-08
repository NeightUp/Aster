#pragma once

#include <nlohmann/json.hpp>

#include <stdexcept>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace Aster::Detail
{

	inline nlohmann::json ParseJsonDocument(std::string_view document, size_t maxBytes)
	{
		using Json = nlohmann::json;
		if (document.size() > maxBytes)
			throw std::invalid_argument("JSON document exceeds size limit");
		std::vector<std::unordered_set<std::string>> keys;
		auto callback = [&keys](int depth, Json::parse_event_t event, Json& value)
		{
			if (depth > 64)
				throw std::invalid_argument("JSON document exceeds nesting limit");
			if (event == Json::parse_event_t::object_start)
				keys.emplace_back();
			else if (event == Json::parse_event_t::object_end)
				keys.pop_back();
			else if (event == Json::parse_event_t::key && !keys.back().insert(value.get<std::string>()).second)
				throw std::invalid_argument("JSON document contains duplicate object keys");
			return true;
		};
		return Json::parse(document.begin(), document.end(), callback);
	}

}
