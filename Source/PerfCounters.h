#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>

//Lightweight host-side timing counters used by the performance overlay.
//All values are accumulated nanoseconds; the overlay samples and resets them.
namespace PerfCounters
{
	//Time the emulation (EE) thread spent sleeping in the frame limiter
	inline std::atomic<uint64_t> eeLimiterWaitNs{0};
	//Time the emulation (EE) thread spent blocked waiting for the GS thread at vblank
	inline std::atomic<uint64_t> eeGsSyncWaitNs{0};
	//Time the GS thread spent idle waiting for work
	inline std::atomic<uint64_t> gsIdleNs{0};

	class CScopedTimer
	{
	public:
		explicit CScopedTimer(std::atomic<uint64_t>& counter)
		    : m_counter(counter)
		    , m_start(std::chrono::steady_clock::now())
		{
		}
		~CScopedTimer()
		{
			auto elapsed = std::chrono::steady_clock::now() - m_start;
			m_counter += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count());
		}

	private:
		std::atomic<uint64_t>& m_counter;
		std::chrono::steady_clock::time_point m_start;
	};
}
