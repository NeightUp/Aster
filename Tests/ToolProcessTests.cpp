#include "Aster/Core/CommandLine.h"
#include "Aster/Core/Path.h"
#include "Aster/Core/UUID.h"
#include "Aster/Editor/ToolProcess.h"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <source_location>
#include <thread>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace
{
	void Check(bool value, std::source_location location = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Tool process check failed at line " + std::to_string(location.line()));
	}
	template <typename Function>
	void Reject(Function&& function)
	{
		try
		{
			function();
		}
		catch (const std::exception&)
		{
			return;
		}
		throw std::runtime_error("Expected tool process rejection");
	}
}
int main(int argc, char** argv)
{
	try
	{
		const auto arguments = Aster::GetApplicationArguments(argc, argv);
		const auto executable = std::filesystem::absolute(Aster::PathFromUTF8(arguments[0]));
#ifndef _WIN32
		if (arguments.size() == 3 && arguments[1] == "--closed-descriptor")
			return fcntl(std::stoi(arguments[2]), F_GETFD) < 0 && errno == EBADF ? 0 : 2;
#endif
		if (arguments.size() == 3 && arguments[1] == "--marker")
		{
			std::cout << "marker ready" << std::flush;
			std::this_thread::sleep_for(std::chrono::seconds(3));
			std::ofstream output(Aster::PathFromUTF8(arguments[2]));
			output << "descendant survived";
			return output ? 0 : 1;
		}
		if (arguments.size() == 3 && arguments[1] == "--spawn")
		{
#ifdef _WIN32
			auto command =
				L'"' + executable.native() + L"\" --marker \"" + Aster::PathFromUTF8(arguments[2]).native() + L'"';
			STARTUPINFOW startup{};
			startup.cb = sizeof(startup);
			startup.dwFlags = STARTF_USESTDHANDLES;
			startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
			startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
			startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
			PROCESS_INFORMATION child{};
			Check(CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
								 nullptr, &startup, &child) != FALSE);
			CloseHandle(child.hThread);
			WaitForSingleObject(child.hProcess, INFINITE);
			CloseHandle(child.hProcess);
#else
			const auto name = executable.native();
			const auto pid = fork();
			Check(pid >= 0);
			if (!pid)
			{
				execl(name.c_str(), name.c_str(), "--marker", arguments[2].c_str(), static_cast<char*>(nullptr));
				_exit(127);
			}
			while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR)
			{
			}
#endif
			return 0;
		}
		if (arguments.size() >= 2 && arguments[1] == "--echo")
		{
			std::cout << nlohmann::json(std::vector<std::string>(arguments.begin() + 2, arguments.end())).dump();
			return 0;
		}
		if (arguments.size() == 2 && arguments[1] == "--flood")
		{
			std::cout << std::string(256 * 1024, 'a');
			std::cerr << std::string(256 * 1024, 'b');
			return 7;
		}
		if (arguments.size() == 2 && arguments[1] == "--wait")
		{
			std::cout << "started" << std::flush;
			std::this_thread::sleep_for(std::chrono::seconds(30));
			return 0;
		}
		if (arguments.size() != 1)
			throw std::invalid_argument("Unexpected tool test arguments");
		const std::vector<std::string> values{"",
											  "a b",
											  "\"quoted\"",
											  "trailing\\",
											  "slash\\\"quote",
											  "; & | $() %PATH%",
											  "line\nbreak",
											  "\xE4\xB8\xAD\xE6\x96\x87 \xF0\x9F\x9A\x80"};
		auto echoArguments = values;
		echoArguments.insert(echoArguments.begin(), "--echo");
		const auto echo = Aster::RunToolProcess(executable, echoArguments, std::chrono::seconds(5));
		Check(echo.ExitCode == 0 && !echo.TimedOut && !echo.Cancelled && !echo.OutputTruncated &&
			  nlohmann::json::parse(echo.Output) == nlohmann::json(values));
#ifndef _WIN32
		struct Descriptor
		{
			int Value;
			~Descriptor()
			{
				if (Value >= 0)
					close(Value);
			}
		};
		Descriptor file{open("/dev/null", O_RDONLY)};
		Check(file.Value >= 0);
		Descriptor inherited{fcntl(file.Value, F_DUPFD, 64)};
		Check(inherited.Value >= 64 && !(fcntl(inherited.Value, F_GETFD) & FD_CLOEXEC));
		const auto closed = Aster::RunToolProcess(executable, {"--closed-descriptor", std::to_string(inherited.Value)},
												  std::chrono::seconds(5));
		Check(closed.ExitCode == 0 && fcntl(inherited.Value, F_GETFD) >= 0);
#endif
		const auto flood = Aster::RunToolProcess(executable, {"--flood"}, std::chrono::seconds(5));
		Check(flood.ExitCode == 7 && flood.OutputTruncated && flood.Output.size() == 65536 && !flood.TimedOut);
		const auto start = std::chrono::steady_clock::now();
		const auto timeout = Aster::RunToolProcess(executable, {"--wait"}, std::chrono::milliseconds(500));
		Check(timeout.TimedOut && !timeout.Cancelled && timeout.ExitCode != 0 && timeout.Output == "started" &&
			  std::chrono::steady_clock::now() - start < std::chrono::seconds(5));
		const auto marker = executable.parent_path() / ("process-marker-" + Aster::UUID::Generate().ToString());
		const auto descendants =
			Aster::RunToolProcess(executable, {"--spawn", Aster::PathToUTF8(marker)}, std::chrono::seconds(1));
		Check(descendants.TimedOut && descendants.Output == "marker ready");
		std::this_thread::sleep_for(std::chrono::milliseconds(2500));
		Check(!std::filesystem::exists(marker));
		std::stop_source cancellation;
		std::jthread cancel(
			[&]
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(200));
				cancellation.request_stop();
			});
		const auto cancelled =
			Aster::RunToolProcess(executable, {"--wait"}, std::chrono::seconds(5), cancellation.get_token());
		Check(cancelled.Cancelled && !cancelled.TimedOut && cancelled.ExitCode != 0);
		const auto preCancelled =
			Aster::RunToolProcess(executable, {"--wait"}, std::chrono::seconds(5), cancellation.get_token());
		Check(preCancelled.Cancelled && preCancelled.ExitCode == -1 && preCancelled.Output.empty());
		Reject([&] { Aster::RunToolProcess("relative", {}, std::chrono::seconds(1)); });
		Reject([&] { Aster::RunToolProcess(executable, {}, std::chrono::milliseconds::zero()); });
		Reject([&] { Aster::RunToolProcess(executable, {std::string("bad") + '\0'}, std::chrono::seconds(1)); });
		Reject([&]
			   { Aster::RunToolProcess(executable, {std::string(1024 * 1024 + 1, 'x')}, std::chrono::seconds(1)); });
		Reject([&] { Aster::RunToolProcess(executable.parent_path() / "MissingTool", {}, std::chrono::seconds(1)); });
		std::cout << "Tool argv, Unicode, output bounds, exit, timeout and cancellation passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
