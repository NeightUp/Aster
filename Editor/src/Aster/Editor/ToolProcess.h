#pragma once
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <stop_token>
#include <string>
#include <vector>

namespace Aster
{
	struct ToolProcessResult
	{
		int64_t ExitCode = -1;
		bool TimedOut = false, Cancelled = false, OutputTruncated = false;
		std::string Output;
	};
	// Blocking, editor-only tool adapter; call from a worker using owned inputs.
	// No shell or PATH lookup. stdin is null; stdout/stderr share a drained pipe
	// retaining at most 64 KiB. Cancelling/timeout terminates the owned process
	// group/job and reaps the direct child before returning. Environment and CWD
	// are inherited; callers must not concurrently mutate the process environment.
	// On Unix, the host must not ignore SIGCHLD or reap this adapter's children.
	// This is process lifecycle management for trusted tools, not a sandbox.
	ToolProcessResult RunToolProcess(const std::filesystem::path& executable, const std::vector<std::string>& arguments,
									 std::chrono::milliseconds timeout, std::stop_token stop = {});
}
