#pragma once

#include <string>
#include <vector>

namespace Aster
{

	// Owns copies of application arguments. Windows reads the native Unicode
	// command line instead of the CRT's lossy ANSI argv; other platforms copy argv.
	// Call at application startup before modifying argv. Invalid UTF-16 is rejected.
	std::vector<std::string> GetApplicationArguments(int argc, char** argv);

}
