#include "Aster/Assets/GltfJSON.h"
#include <charconv>
#include <cmath>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <system_error>
#include <utility>
#include <vector>

namespace Aster::Detail
{
	namespace
	{
		constexpr size_t MaxBytes = 64 * 1024 * 1024;

		// Streaming JSON normalization avoids a second scene-sized DOM. The pinned
		// parser validates UTF-8 and surrogate pairs and lends each decoded string
		// only during its callback. No parser string or source view is retained.
		class GltfJsonWriter final : public nlohmann::json_sax<nlohmann::json>
		{
		public:
			explicit GltfJsonWriter(size_t bytes)
			{
				m_Output.reserve(bytes);
			}
			bool null() override
			{
				return Literal("null");
			}
			bool boolean(bool value) override
			{
				return Literal(value ? "true" : "false");
			}
			bool number_integer(number_integer_t value) override
			{
				return Integer(value);
			}
			bool number_unsigned(number_unsigned_t value) override
			{
				return Integer(value);
			}
			bool number_float(number_float_t value, const string_t& token) override
			{
				if (!std::isfinite(value))
					throw std::invalid_argument("glTF JSON contains a non-finite number");
				return Literal(token);
			}
			bool string(string_t& value) override
			{
				ValuePrefix();
				WriteString(value);
				return true;
			}
			bool binary(binary_t&) override
			{
				return false;
			}
			bool start_object(size_t) override
			{
				return Start(false);
			}
			bool start_array(size_t) override
			{
				return Start(true);
			}
			bool key(string_t& value) override
			{
				if (!m_Frames.back().First)
					Append(",");
				m_Frames.back().First = false;
				WriteString(value);
				Append(":");
				return true;
			}
			bool end_object() override
			{
				return End("}");
			}
			bool end_array() override
			{
				return End("]");
			}
			bool parse_error(size_t, const std::string&, const nlohmann::json::exception&) override
			{
				throw std::invalid_argument("Invalid glTF JSON encoding or syntax");
			}
			std::string TakeOutput()
			{
				return std::move(m_Output);
			}

		private:
			struct Frame
			{
				bool Array;
				bool First = true;
			};
			void Append(std::string_view bytes)
			{
				if (bytes.size() > MaxBytes - m_Output.size())
					throw std::invalid_argument("Canonical glTF JSON exceeds 64 MiB");
				m_Output.append(bytes);
			}
			void ValuePrefix()
			{
				if (!m_Frames.empty() && m_Frames.back().Array)
				{
					if (!m_Frames.back().First)
						Append(",");
					m_Frames.back().First = false;
				}
			}
			bool Literal(std::string_view token)
			{
				ValuePrefix();
				Append(token);
				return true;
			}
			template <typename T>
			bool Integer(T value)
			{
				char bytes[32];
				const auto result = std::to_chars(bytes, bytes + sizeof(bytes), value);
				if (result.ec != std::errc{})
					throw std::runtime_error("Cannot encode glTF JSON integer");
				return Literal(std::string_view(bytes, static_cast<size_t>(result.ptr - bytes)));
			}
			bool Start(bool array)
			{
				if (m_Frames.size() >= 256)
					throw std::invalid_argument("glTF JSON exceeds nesting limit 256");
				ValuePrefix();
				Append(array ? "[" : "{");
				m_Frames.push_back({array});
				return true;
			}
			bool End(std::string_view token)
			{
				Append(token);
				m_Frames.pop_back();
				return true;
			}
			void WriteString(std::string_view value)
			{
				Append("\"");
				size_t start = 0;
				for (size_t index = 0; index < value.size(); ++index)
				{
					const auto byte = static_cast<unsigned char>(value[index]);
					if (byte >= 32 && byte != '"' && byte != '\\')
						continue;
					Append(value.substr(start, index - start));
					start = index + 1;
					switch (byte)
					{
					case 0:
						throw std::invalid_argument("glTF JSON strings must not contain NUL bytes");
					case '"':
						Append("\\\"");
						break;
					case '\\':
						Append("\\\\");
						break;
					case '\b':
						Append("\\b");
						break;
					case '\f':
						Append("\\f");
						break;
					case '\n':
						Append("\\n");
						break;
					case '\r':
						Append("\\r");
						break;
					case '\t':
						Append("\\t");
						break;
					default:
					{
						constexpr char hex[] = "0123456789abcdef";
						const char escaped[]{'\\', 'u', '0', '0', hex[byte >> 4], hex[byte & 15]};
						Append(std::string_view(escaped, sizeof(escaped)));
						break;
					}
					}
				}
				Append(value.substr(start));
				Append("\"");
			}
			std::string m_Output;
			std::vector<Frame> m_Frames;
		};

		std::string NormalizeJSON(std::string_view source)
		{
			GltfJsonWriter writer(source.size());
			if (!nlohmann::json::sax_parse(source.begin(), source.end(), &writer))
				throw std::invalid_argument("Invalid glTF JSON");
			return writer.TakeOutput();
		}
		uint32_t ReadLE(std::string_view bytes, size_t offset)
		{
			uint32_t result = 0;
			for (size_t index = 0; index < 4; ++index)
				result |= static_cast<uint32_t>(static_cast<unsigned char>(bytes[offset + index])) << (index * 8);
			return result;
		}
		void WriteLE(std::string& bytes, size_t offset, uint32_t value)
		{
			for (size_t index = 0; index < 4; ++index)
				bytes[offset + index] = static_cast<char>((value >> (index * 8)) & 255);
		}
	}

	std::string CanonicalizeGltfSource(std::string_view source)
	{
		if (source.empty() || source.size() > MaxBytes)
			throw std::invalid_argument("glTF source must contain at most 64 MiB");
		if (!source.starts_with("glTF"))
			return NormalizeJSON(source);
		if (source.size() < 20 || ReadLE(source, 4) != 2 || ReadLE(source, 8) != source.size() ||
			ReadLE(source, 16) != 0x4e4f534a)
			throw std::invalid_argument("Invalid GLB header or JSON chunk");
		const auto jsonBytes = ReadLE(source, 12);
		if (jsonBytes % 4 || jsonBytes > source.size() - 20)
			throw std::invalid_argument("Invalid GLB JSON chunk length");
		auto json = NormalizeJSON(source.substr(20, jsonBytes));
		while (json.size() % 4)
			json.push_back(' ');
		const auto tail = source.substr(20 + jsonBytes);
		if (20 + json.size() + tail.size() > MaxBytes)
			throw std::invalid_argument("Canonical GLB source exceeds 64 MiB");
		std::string result(source.substr(0, 20));
		result.append(json);
		result.append(tail);
		WriteLE(result, 8, static_cast<uint32_t>(result.size()));
		WriteLE(result, 12, static_cast<uint32_t>(json.size()));
		return result;
	}
}
