#include <barrier>
#include <thread>

// Deliberate race in a standalone development probe, never engine/runtime code.
// The harness requires a ThreadSanitizer diagnostic and its configured exit code.
int main()
{
	int counter = 0;
	std::barrier start(3);
	auto increment = [&]
	{
		start.arrive_and_wait();
		++counter;
	};
	std::thread first(increment), second(increment);
	start.arrive_and_wait();
	first.join();
	second.join();
	return counter == 2 ? 0 : 1;
}
