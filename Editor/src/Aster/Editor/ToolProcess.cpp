#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#endif
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include "Aster/Editor/ToolProcess.h"
#include "Aster/Core/Path.h"
#include <algorithm>
#include <array>
#include <memory>
#include <stdexcept>
#include <system_error>
#include <thread>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __APPLE__
#include <crt_externs.h>
#else
extern char** environ;
#endif
#endif

namespace Aster
{
	namespace
	{
		void Append(ToolProcessResult& result, const char* bytes, size_t count)
		{
			const auto retained = std::min(count, 65536 - result.Output.size());
			result.Output.append(bytes, retained);
			result.OutputTruncated |= retained != count;
		}
#ifdef _WIN32
		void Check(BOOL result)
		{
			if (!result)
				throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Tool process");
		}
		struct HandleCloser
		{
			void operator()(void* handle) const noexcept
			{
				if (handle && handle != INVALID_HANDLE_VALUE)
					CloseHandle(handle);
			}
		};
		using Handle = std::unique_ptr<void, HandleCloser>;
		std::wstring Quote(std::wstring_view argument)
		{
			std::wstring text(1, L'"');
			size_t slashes = 0;
			for (wchar_t character : argument)
			{
				if (character == L'\\')
					++slashes;
				else
				{
					text.append(slashes * (character == L'"' ? 2 : 1), L'\\');
					if (character == L'"')
						text += L'\\';
					text += character;
					slashes = 0;
				}
			}
			text.append(slashes * 2, L'\\');
			text += L'"';
			return text;
		}
		struct Attributes
		{
			std::vector<unsigned char> Storage;
			LPPROC_THREAD_ATTRIBUTE_LIST List = nullptr;
			Attributes()
			{
				SIZE_T size = 0;
				InitializeProcThreadAttributeList(nullptr, 2, 0, &size);
				Storage.resize(size);
				auto* list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(Storage.data());
				Check(InitializeProcThreadAttributeList(list, 2, 0, &size));
				List = list;
			}
			~Attributes()
			{
				if (List)
					DeleteProcThreadAttributeList(List);
			}
			Attributes(const Attributes&) = delete;
			Attributes& operator=(const Attributes&) = delete;
		};
#else
		void Check(int result)
		{
			if (result)
				throw std::system_error(result, std::generic_category(), "Tool process");
		}
		struct Descriptor
		{
			int Value = -1;
			explicit Descriptor(int value) : Value(value)
			{
			}
			Descriptor(const Descriptor&) = delete;
			Descriptor& operator=(const Descriptor&) = delete;
			~Descriptor()
			{
				if (Value >= 0)
					close(Value);
			}
		};
		struct SpawnActions
		{
			posix_spawn_file_actions_t Value;
			SpawnActions()
			{
				Check(posix_spawn_file_actions_init(&Value));
			}
			~SpawnActions()
			{
				posix_spawn_file_actions_destroy(&Value);
			}
			SpawnActions(const SpawnActions&) = delete;
			SpawnActions& operator=(const SpawnActions&) = delete;
		};
		struct SpawnAttributes
		{
			posix_spawnattr_t Value;
			SpawnAttributes()
			{
				Check(posix_spawnattr_init(&Value));
			}
			~SpawnAttributes()
			{
				posix_spawnattr_destroy(&Value);
			}
			SpawnAttributes(const SpawnAttributes&) = delete;
			SpawnAttributes& operator=(const SpawnAttributes&) = delete;
		};
		struct Child
		{
			pid_t PID = 0;
			explicit Child(pid_t pid) : PID(pid)
			{
			}
			Child(const Child&) = delete;
			Child& operator=(const Child&) = delete;
			~Child()
			{
				if (PID > 0)
				{
					// The child stays unreaped until group cleanup, preventing PID reuse.
					kill(-PID, SIGKILL);
					while (waitpid(PID, nullptr, 0) < 0 && errno == EINTR)
					{
					}
				}
			}
		};
#endif
	}

	ToolProcessResult RunToolProcess(const std::filesystem::path& executable, const std::vector<std::string>& arguments,
									 std::chrono::milliseconds timeout, std::stop_token stop)
	{
		const auto name = PathToUTF8(executable);
		if (!executable.is_absolute() || name.find('\0') != std::string::npos || name.size() > 1024 * 1024 ||
			timeout <= std::chrono::milliseconds::zero() || timeout > std::chrono::hours(1) || arguments.size() > 4096)
			throw std::invalid_argument("Invalid tool executable, timeout or argument count");
		size_t total = name.size();
		for (const auto& argument : arguments)
		{
			if (argument.find('\0') != std::string::npos || argument.size() > 1024 * 1024 - total)
				throw std::invalid_argument("Invalid or oversized tool arguments");
			total += argument.size();
		}
		ToolProcessResult result;
		if (stop.stop_requested())
		{
			result.Cancelled = true;
			return result;
		}
		const auto deadline = std::chrono::steady_clock::now() + timeout;
		std::array<char, 8192> buffer;
#ifdef _WIN32
		std::wstring commandLine = Quote(executable.native());
		for (const auto& argument : arguments)
			commandLine += L' ' + Quote(PathFromUTF8(argument).native());
		if (commandLine.size() >= 32767)
			throw std::invalid_argument("Tool command line exceeds the Windows limit");
		SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
		HANDLE read = nullptr, write = nullptr;
		Check(CreatePipe(&read, &write, &security, 0));
		Handle input(read), output(write);
		Check(SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0));
		Handle nullInput(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING,
									 FILE_ATTRIBUTE_NORMAL, nullptr));
		if (nullInput.get() == INVALID_HANDLE_VALUE)
			Check(FALSE);
		// The job is assigned at creation, before tool code or descendants run.
		Handle job(CreateJobObjectW(nullptr, nullptr));
		if (!job)
			Check(FALSE);
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
		limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		Check(SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof(limits)));
		HANDLE inherited[]{write, nullInput.get()};
		HANDLE jobs[]{job.get()};
		Attributes attributes;
		Check(UpdateProcThreadAttribute(attributes.List, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited,
										sizeof(inherited), nullptr, nullptr));
		// MinGW exposes the SDK enum but omits the JOB_LIST convenience macro.
		constexpr DWORD_PTR jobList = ProcThreadAttributeValue(ProcThreadAttributeJobList, FALSE, TRUE, FALSE);
		Check(UpdateProcThreadAttribute(attributes.List, 0, jobList, jobs, sizeof(jobs), nullptr, nullptr));
		STARTUPINFOEXW startup{};
		startup.StartupInfo.cb = sizeof(startup);
		startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
		startup.StartupInfo.hStdInput = nullInput.get();
		startup.StartupInfo.hStdOutput = write;
		startup.StartupInfo.hStdError = write;
		startup.lpAttributeList = attributes.List;
		PROCESS_INFORMATION information{};
		Check(CreateProcessW(executable.c_str(), commandLine.data(), nullptr, nullptr, TRUE,
							 CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr, &startup.StartupInfo,
							 &information));
		Handle process(information.hProcess), thread(information.hThread);
		output.reset();
		for (;;)
		{
			DWORD available = 0;
			if (!PeekNamedPipe(read, nullptr, 0, nullptr, &available, nullptr))
			{
				if (GetLastError() != ERROR_BROKEN_PIPE)
					Check(FALSE);
			}
			if (available)
			{
				DWORD count = 0;
				Check(ReadFile(read, buffer.data(), std::min(available, static_cast<DWORD>(buffer.size())), &count,
							   nullptr));
				Append(result, buffer.data(), count);
			}
			const auto state = WaitForSingleObject(process.get(), 0);
			if (state == WAIT_FAILED)
				Check(FALSE);
			if (state == WAIT_OBJECT_0 && !available)
				break;
			if (stop.stop_requested() || std::chrono::steady_clock::now() >= deadline)
			{
				result.Cancelled = stop.stop_requested();
				result.TimedOut = !result.Cancelled;
				Check(TerminateJobObject(job.get(), 1));
				if (WaitForSingleObject(process.get(), INFINITE) != WAIT_OBJECT_0)
					Check(FALSE);
				break;
			}
			if (!available)
				std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		DWORD code = 0;
		Check(GetExitCodeProcess(process.get(), &code));
		result.ExitCode = code;
#else
		int pipes[2];
#ifdef __linux__
		if (pipe2(pipes, O_CLOEXEC) < 0)
#else
		if (pipe(pipes) < 0)
#endif
			Check(errno);
		Descriptor input{pipes[0]}, output{pipes[1]};
		// Reserve descriptors above stdio, including when the host closed stdin.
		for (auto* descriptor : {&input, &output})
		{
			const int replacement = fcntl(descriptor->Value, F_DUPFD_CLOEXEC, 3);
			if (replacement < 0)
				Check(errno);
			close(descriptor->Value);
			descriptor->Value = replacement;
		}
		if (fcntl(input.Value, F_SETFL, O_NONBLOCK) < 0)
			Check(errno);
		SpawnActions actions;
		Check(posix_spawn_file_actions_addopen(&actions.Value, STDIN_FILENO, "/dev/null", O_RDONLY, 0));
		Check(posix_spawn_file_actions_adddup2(&actions.Value, output.Value, STDOUT_FILENO));
		Check(posix_spawn_file_actions_adddup2(&actions.Value, output.Value, STDERR_FILENO));
		Check(posix_spawn_file_actions_addclose(&actions.Value, input.Value));
		Check(posix_spawn_file_actions_addclose(&actions.Value, output.Value));
		SpawnAttributes attributes;
		Check(posix_spawnattr_setpgroup(&attributes.Value, 0));
#ifdef __APPLE__
		Check(posix_spawnattr_setflags(&attributes.Value, POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_CLOEXEC_DEFAULT));
#else
		// Ubuntu 24's glibc supports closing unrelated host descriptors at spawn.
		Check(posix_spawn_file_actions_addclosefrom_np(&actions.Value, 3));
		Check(posix_spawnattr_setflags(&attributes.Value, POSIX_SPAWN_SETPGROUP));
#endif
		std::vector<std::string> owned{name};
		owned.insert(owned.end(), arguments.begin(), arguments.end());
		std::vector<char*> argv;
		for (auto& argument : owned)
			argv.push_back(argument.data());
		argv.push_back(nullptr);
#ifdef __APPLE__
		auto environment = *_NSGetEnviron();
#else
		auto environment = environ;
#endif
		pid_t pid = 0;
		Check(posix_spawn(&pid, executable.c_str(), &actions.Value, &attributes.Value, argv.data(), environment));
		Child child{pid};
		close(output.Value);
		output.Value = -1;
		bool eof = false;
		for (;;)
		{
			const auto count = read(input.Value, buffer.data(), buffer.size());
			if (count > 0)
				Append(result, buffer.data(), static_cast<size_t>(count));
			else if (!count)
				eof = true;
			else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
				Check(errno);
			siginfo_t state{};
			if (waitid(P_PID, static_cast<id_t>(child.PID), &state, WEXITED | WNOHANG | WNOWAIT) < 0 && errno != EINTR)
				Check(errno);
			if (state.si_pid == child.PID && eof)
				break;
			if (stop.stop_requested() || std::chrono::steady_clock::now() >= deadline)
			{
				result.Cancelled = stop.stop_requested();
				result.TimedOut = !result.Cancelled;
				break;
			}
			if (count <= 0)
				std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		// Also retire unexpected descendants after successful direct-child exit.
		kill(-child.PID, SIGKILL);
		int code = 0;
		pid_t waited;
		do
		{
			waited = waitpid(child.PID, &code, 0);
		} while (waited < 0 && errno == EINTR);
		if (waited < 0)
			Check(errno);
		child.PID = 0;
		result.ExitCode = WIFEXITED(code) ? WEXITSTATUS(code) : 128 + WTERMSIG(code);
#endif
		return result;
	}
}
