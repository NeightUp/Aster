#pragma once

#include <array>
#include <compare>
#include <cstdint>
#include <string>
#include <string_view>

namespace Aster
{

	class UUID
	{
	public:
		UUID() = default;
		static UUID Generate();
		static UUID Parse(std::string_view value);
		std::string ToString() const;
		bool IsNil() const noexcept;
		auto operator<=>(const UUID&) const = default;

	private:
		std::array<uint8_t, 16> m_Bytes{};
	};

}
