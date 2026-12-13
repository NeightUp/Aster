#include "FrameBenchmark.h"
#include <iostream>
#include <limits>
#include <source_location>
#include <string>

namespace
{
	void Check(bool value, std::source_location where = std::source_location::current())
	{
		if (!value)
			throw std::runtime_error("Benchmark check failed at line " + std::to_string(where.line()));
	}
	template <typename Exception, typename Function>
	void Reject(Function&& function)
	{
		try
		{
			function();
		}
		catch (const Exception&)
		{
			return;
		}
		throw std::runtime_error("Expected benchmark rejection");
	}
	void Warmup(Aster::FrameBenchmark& benchmark)
	{
		for (uint32_t frame = 0; frame < Aster::FrameBenchmark::s_WarmupFrames; ++frame)
			benchmark.Record({10, 20, 100}, 32 + frame, 32); // Warmup extent/times do not enter the measured dataset.
	}
}

int main()
{
	try
	{
		Reject<std::invalid_argument>([] { Aster::FrameBenchmark invalid(0); });
		Reject<std::invalid_argument>([] { Aster::FrameBenchmark invalid(Aster::FrameBenchmark::s_MaxSamples + 1); });
		Aster::FrameBenchmark benchmark(4);
		Reject<std::logic_error>([&] { benchmark.GetSummary(); });
		for (const auto& invalid :
			 {Aster::FrameTimings{-1, 0, 0}, Aster::FrameTimings{0, std::numeric_limits<double>::quiet_NaN(), 0},
			  Aster::FrameTimings{0, 0, std::numeric_limits<double>::infinity()},
			  Aster::FrameTimings{200000, 100001, 0}, Aster::FrameTimings{std::numeric_limits<double>::max(), 1, 1}})
			Reject<std::invalid_argument>([&] { benchmark.Record(invalid, 64, 32); });
		Warmup(benchmark);
		Check(!benchmark.IsComplete());
		Reject<std::logic_error>([&] { benchmark.GetSummary(); });
		Reject<std::invalid_argument>([&] { benchmark.Record({}, 0, 32); });
		benchmark.Record({0.25, 1, 8}, 64, 32);
		Reject<std::invalid_argument>([&] { benchmark.Record({}, 65, 32); });
		benchmark.Record({0.25, 1, 2}, 64, 32);
		benchmark.Record({0.25, 1, 6}, 64, 32);
		Check(!benchmark.IsComplete());
		benchmark.Record({0.25, 1, 4}, 64, 32);
		Check(benchmark.IsComplete());
		const auto summary = benchmark.GetSummary();
		Check(summary.Samples == 4 && summary.Width == 64 && summary.Height == 32);
		Check(summary.Frame.MinMilliseconds == 3.25 && summary.Frame.MeanMilliseconds == 6.25 &&
			  summary.Frame.P50Milliseconds == 5.25 && summary.Frame.P95Milliseconds == 9.25 &&
			  summary.Frame.MaxMilliseconds == 9.25);
		Check(summary.Present.MinMilliseconds == 2 && summary.Present.MeanMilliseconds == 5 &&
			  summary.Present.P50Milliseconds == 4 && summary.Present.P95Milliseconds == 8);
		Check(summary.Poll.MeanMilliseconds == 0.25 && summary.Update.MaxMilliseconds == 1);
		Reject<std::logic_error>([&] { benchmark.Record({}, 64, 32); });
		Check(benchmark.GetSummary().Frame.MeanMilliseconds == summary.Frame.MeanMilliseconds);
		for (uint32_t count : {1u, Aster::FrameBenchmark::s_MaxSamples})
		{
			Aster::FrameBenchmark boundary(count);
			Warmup(boundary);
			for (uint32_t frame = 0; frame < count; ++frame)
				boundary.Record({}, 1, 1);
			Check(boundary.IsComplete() && boundary.GetSummary().Frame.P95Milliseconds == 0);
		}
		std::cout << "Benchmark warmup, quantiles, limits, fixed extent and failed-record recovery passed\n";
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
