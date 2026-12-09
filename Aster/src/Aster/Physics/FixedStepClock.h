#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace Aster
{
	struct FixedStepResult
	{
		size_t Steps = 0;
		double DroppedSeconds = 0;
	};
	// Bounded 60-Hz catch-up. Failed callbacks keep their pending time; successful
	// callbacks consume one tick. Long pauses cannot cause an unbounded frame.
	class FixedStepClock
	{
	public:
		static constexpr double Delta = 1.0 / 60.0;
		static constexpr size_t MaxSteps = 8;
		template <typename Function>
		FixedStepResult Advance(double elapsed, Function&& step)
		{
			if (!std::isfinite(elapsed) || elapsed < 0)
				throw std::invalid_argument("Simulation elapsed time must be finite and nonnegative");
			double accepted = std::min(elapsed, 0.25);
			FixedStepResult result{0, elapsed - accepted};
			m_Accumulator += accepted;
			while (m_Accumulator + 1e-12 >= Delta && result.Steps < MaxSteps)
			{
				step();
				m_Accumulator = std::max(0.0, m_Accumulator - Delta);
				++result.Steps;
			}
			if (m_Accumulator >= Delta)
			{
				double remaining = std::fmod(m_Accumulator, Delta);
				result.DroppedSeconds += m_Accumulator - remaining;
				m_Accumulator = remaining;
			}
			return result;
		}
		double GetInterpolation() const
		{
			return std::clamp(m_Accumulator / Delta, 0.0, 1.0);
		}

	private:
		double m_Accumulator = 0;
	};
}
