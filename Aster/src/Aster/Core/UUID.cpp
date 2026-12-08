#include "Aster/Core/UUID.h"

#include <algorithm>
#include <random>
#include <stdexcept>

namespace Aster
{

	UUID UUID::Generate()
	{
		static thread_local std::mt19937_64 s_Random(
			[]
			{
				std::random_device entropy;
				std::array<uint32_t, 8> seed{};
				for (auto& value : seed)
					value = entropy();
				std::seed_seq sequence(seed.begin(), seed.end());
				return std::mt19937_64(sequence);
			}());
		UUID result;
		for (size_t offset = 0; offset < 16; offset += 8)
		{
			uint64_t value = s_Random();
			for (size_t index = 0; index < 8; ++index)
				result.m_Bytes[offset + index] = static_cast<uint8_t>(value >> (index * 8));
		}
		result.m_Bytes[6] = static_cast<uint8_t>((result.m_Bytes[6] & 0x0f) | 0x40);
		result.m_Bytes[8] = static_cast<uint8_t>((result.m_Bytes[8] & 0x3f) | 0x80);
		return result;
	}

	UUID UUID::Parse(std::string_view value)
	{
		if (value.size() != 36)
			throw std::invalid_argument("UUID must contain 36 canonical characters");
		auto digit = [](char character) -> uint8_t
		{
			if (character >= '0' && character <= '9')
				return static_cast<uint8_t>(character - '0');
			if (character >= 'a' && character <= 'f')
				return static_cast<uint8_t>(character - 'a' + 10);
			if (character >= 'A' && character <= 'F')
				return static_cast<uint8_t>(character - 'A' + 10);
			throw std::invalid_argument("UUID contains a non-hexadecimal character");
		};
		UUID result;
		size_t position = 0;
		for (size_t index = 0; index < result.m_Bytes.size(); ++index)
		{
			if (index == 4 || index == 6 || index == 8 || index == 10)
				if (value[position++] != '-')
					throw std::invalid_argument("UUID separators are invalid");
			result.m_Bytes[index] = static_cast<uint8_t>((digit(value[position]) << 4) | digit(value[position + 1]));
			position += 2;
		}
		return result;
	}

	std::string UUID::ToString() const
	{
		constexpr char Digits[] = "0123456789abcdef";
		std::string result;
		result.reserve(36);
		for (size_t index = 0; index < m_Bytes.size(); ++index)
		{
			if (index == 4 || index == 6 || index == 8 || index == 10)
				result += '-';
			result += Digits[m_Bytes[index] >> 4];
			result += Digits[m_Bytes[index] & 0x0f];
		}
		return result;
	}

	bool UUID::IsNil() const noexcept
	{
		return std::all_of(m_Bytes.begin(), m_Bytes.end(), [](uint8_t value) { return value == 0; });
	}

}
