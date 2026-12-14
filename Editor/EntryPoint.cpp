int RunEditor(int argc, char** argv);

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	// RunEditor reads the Unicode native command line on Windows.
	return RunEditor(0, nullptr);
}
#else
int main(int argc, char** argv)
{
	return RunEditor(argc, argv);
}
#endif
