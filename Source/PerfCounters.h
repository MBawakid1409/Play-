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

	//Breakdown of the emulation (EE) thread's work
	inline std::atomic<uint64_t> eeCpuNs{0}; //EE (R5900) code execution
	inline std::atomic<uint64_t> vu0Ns{0};   //VU0 execution
	inline std::atomic<uint64_t> vu1Ns{0};   //VU1 execution (most 3D geometry work)
	inline std::atomic<uint64_t> iopNs{0};   //IOP execution
	inline std::atomic<uint64_t> spuNs{0};   //SPU2 (sound) rendering

	//Guest side EE idle detection (in EE cycles): how much of the PS2 CPU time
	//the game spent in a detected idle loop
	inline std::atomic<uint64_t> eeGuestIdleTicks{0};
	inline std::atomic<uint64_t> eeGuestTotalTicks{0};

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
