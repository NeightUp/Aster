#pragma once

#include <nlohmann/json.hpp>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace Aster::Detail
{

	// The SAX names follow the upstream interface. This pass validates without
	// building/filtering a DOM: the pinned DOM callback parser scans parent arrays
	// for discarded elements after each object and is quadratic on large scenes.
	class JsonDocumentValidator final : public nlohmann::json_sax<nlohmann::json>
	{
	public:
		bool null() override
		{
			return CheckDepth();
		}
		bool boolean(bool) override
		{
			return CheckDepth();
		}
		bool number_integer(number_integer_t) override
		{
			return CheckDepth();
		}
		bool number_unsigned(number_unsigned_t) override
		{
			return CheckDepth();
		}
		bool number_float(number_float_t, const string_t&) override
		{
			return CheckDepth();
		}
		bool string(string_t&) override
		{
			return CheckDepth();
		}
		bool binary(binary_t&) override
		{
			return CheckDepth();
		}
		bool start_object(size_t) override
		{
			CheckDepth();
			++m_Depth;
			m_Keys.emplace_back();
			return true;
		}
		bool key(string_t& value) override
		{
			CheckDepth();
			if (!m_Keys.back().insert(value).second)
				throw std::invalid_argument("JSON document contains duplicate object keys");
			return true;
		}
		bool end_object() override
		{
			m_Keys.pop_back();
			--m_Depth;
			return CheckDepth();
		}
		bool start_array(size_t) override
		{
			CheckDepth();
			++m_Depth;
			return true;
		}
		bool end_array() override
		{
			--m_Depth;
			return CheckDepth();
		}
		bool parse_error(size_t, const std::string&, const nlohmann::json::exception& error) override
		{
			throw std::invalid_argument(std::string("Invalid JSON document: ") + error.what());
		}

	private:
		bool CheckDepth() const
		{
			if (m_Depth > 64)
				throw std::invalid_argument("JSON document exceeds nesting limit");
			return true;
		}
		size_t m_Depth = 0;
		std::vector<std::unordered_set<std::string>> m_Keys;
	};

	inline nlohmann::json ParseJsonDocument(std::string_view document, size_t maxBytes)
	{
		using Json = nlohmann::json;
		if (document.size() > maxBytes)
			throw std::invalid_argument("JSON document exceeds size limit");
		JsonDocumentValidator validator;
		if (!Json::sax_parse(document.begin(), document.end(), &validator))
			throw std::invalid_argument("Invalid JSON document");
		return Json::parse(document.begin(), document.end());
	}

}
