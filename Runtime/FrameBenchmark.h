#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace Aster
{
	struct FrameTimings
	{
		double PollMilliseconds = 0, UpdateMilliseconds = 0, PresentMilliseconds = 0;
	};
	struct TimingStatistics
	{
		double MinMilliseconds, MeanMilliseconds, P50Milliseconds, P95Milliseconds, MaxMilliseconds;
	};
	struct FrameBenchmarkSummary
	{
		uint32_t Samples, Width, Height;
		TimingStatistics Frame, Poll, Update, Present;
	};
	// Runtime diagnostics, owned by the application thread. Storage is reserved
	// before timing starts. Rejected records leave the collected samples unchanged.
	class FrameBenchmark
	{
	public:
		static constexpr uint32_t s_WarmupFrames = 16, s_MaxSamples = 3600;
		explicit FrameBenchmark(uint32_t samples) : m_TargetSamples(samples)
		{
			if (samples == 0 || samples > s_MaxSamples)
				throw std::invalid_argument("Benchmark sample count must be in [1,3600]");
			m_Samples.reserve(samples);
		}
		bool IsComplete() const
		{
			return m_Samples.size() == m_TargetSamples;
		}
		void Record(const FrameTimings& timings, uint32_t width, uint32_t height)
		{
			if (IsComplete())
				throw std::logic_error("Benchmark is already complete");
			if (!width || !height || !std::isfinite(timings.PollMilliseconds) ||
				!std::isfinite(timings.UpdateMilliseconds) || !std::isfinite(timings.PresentMilliseconds) ||
				timings.PollMilliseconds < 0 || timings.UpdateMilliseconds < 0 || timings.PresentMilliseconds < 0 ||
				timings.PollMilliseconds + timings.UpdateMilliseconds + timings.PresentMilliseconds > 300000)
				throw std::invalid_argument(
					"Benchmark needs finite nonnegative frame times within five minutes and a framebuffer");
			if (m_WarmupFrames < s_WarmupFrames)
			{
				++m_WarmupFrames;
				return;
			}
			if (!m_Samples.empty() && (width != m_Width || height != m_Height))
				throw std::invalid_argument("Benchmark framebuffer changed during measurement");
			m_Samples.push_back(timings);
			m_Width = width;
			m_Height = height;
		}
		FrameBenchmarkSummary GetSummary() const
		{
			if (!IsComplete())
				throw std::logic_error("Benchmark has not collected all requested samples");
			auto statistics = [&](auto value)
			{
				std::vector<double> times;
				times.reserve(m_Samples.size());
				for (const auto& sample : m_Samples)
					times.push_back(value(sample));
				std::sort(times.begin(), times.end());
				// Nearest-rank percentiles, including the one-sample boundary.
				return TimingStatistics{
					times.front(), std::accumulate(times.begin(), times.end(), 0.0) / static_cast<double>(times.size()),
					times[(times.size() * 50 + 99) / 100 - 1], times[(times.size() * 95 + 99) / 100 - 1], times.back()};
			};
			return {static_cast<uint32_t>(m_Samples.size()),
					m_Width,
					m_Height,
					statistics(
						[](const auto& sample)
						{ return sample.PollMilliseconds + sample.UpdateMilliseconds + sample.PresentMilliseconds; }),
					statistics([](const auto& sample) { return sample.PollMilliseconds; }),
					statistics([](const auto& sample) { return sample.UpdateMilliseconds; }),
					statistics([](const auto& sample) { return sample.PresentMilliseconds; })};
		}

	private:
		uint32_t m_TargetSamples, m_WarmupFrames = 0, m_Width = 0, m_Height = 0;
		std::vector<FrameTimings> m_Samples;
	};
}
