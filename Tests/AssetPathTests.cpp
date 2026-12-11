#include "Aster/Assets/AssetPath.h"
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace
{
	void CheckPath(std::string_view text, bool expected)
	{
		bool accepted = true;
		try
		{
			Aster::ValidateAssetPath(text);
		}
		catch (const std::invalid_argument&)
		{
			accepted = false;
		}
		if (accepted != expected)
			throw std::runtime_error("Unexpected portable UTF-8 asset path validation result");
	}
}

int main()
{
	try
	{
		for (const auto* scalar : {"\xc2\x80", "\xdf\xbf", "\xe0\xa0\x80", "\xed\x9f\xbf", "\xee\x80\x80",
								   "\xef\xbf\xbf", "\xf0\x90\x80\x80", "\xf4\x8f\xbf\xbf"})
			CheckPath(std::string("Assets/X") + scalar + ".bin", true);
		for (const auto* invalid : {"\x80", "\xbf", "\xc0\xaf", "\xc1\xbf", "\xc2", "\xc2x", "\xe0\xa0", "\xe0\x9f\xbf",
									"\xed\xa0\x80", "\xed\xbf\xbf", "\xef\xbf", "\xf0\x90\x80", "\xf0\x8f\xbf\xbf",
									"\xf4\x90\x80\x80", "\xf5\x80\x80\x80", "\xff"})
			CheckPath(std::string("Assets/X") + invalid + ".bin", false);
		// Every pair of non-ASCII bytes: only the RFC 3629 two-byte range is valid.
		for (unsigned lead = 0x80; lead <= 0xff; ++lead)
			for (unsigned tail = 0x80; tail <= 0xff; ++tail)
				CheckPath(std::string("Assets/X") + static_cast<char>(lead) + static_cast<char>(tail) + ".bin",
						  lead >= 0xc2 && lead <= 0xdf && tail <= 0xbf);
		CheckPath(std::string(4093, 'a') + "\xe4\xb8\xad", true);
		CheckPath(std::string(4094, 'a') + "\xe4\xb8\xad", false);
		CheckPath(std::string(4094, 'a') + "\xe4\xb8", false);
		CheckPath(std::string("Assets/X\0.bin", 13), false);
		std::cout << "Portable UTF-8 scalar boundaries, malformed encodings and byte limits passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
