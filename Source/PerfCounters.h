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

	//Exclusive breakdown of the emulation (EE) thread's work. Zones can nest (ex.: VU1 microprograms
	//started by VIF while processing DMA), time is always charged to the innermost zone only.
	enum ZONE
	{
		ZONE_NONE,
		ZONE_EE,      //EE (R5900) code execution
		ZONE_VU0,     //VU0 microprograms
		ZONE_VU1,     //VU1 microprograms (most 3D geometry work)
		ZONE_IOP,     //IOP code execution
		ZONE_SPU,     //SPU2 (sound) rendering
		ZONE_DEVICES, //DMA, VIF, GIF, IPU, timers, SIF...
		ZONE_EEJIT,   //EE block creation/compilation
		ZONE_COUNT
	};

	inline std::atomic<uint64_t> zoneNs[ZONE_COUNT];

	struct ZONE_STATE
	{
		int current = ZONE_NONE;
		std::chrono::steady_clock::time_point last;
	};
	inline thread_local ZONE_STATE t_zoneState;

	class CZoneScope
	{
	public:
		explicit CZoneScope(int zone)
		{
			auto now = std::chrono::steady_clock::now();
			auto& state = t_zoneState;
			if(state.current != ZONE_NONE)
			{
				zoneNs[state.current] += ToNs(now - state.last);
			}
			m_previous = state.current;
			state.current = zone;
			state.last = now;
		}
		~CZoneScope()
		{
			auto now = std::chrono::steady_clock::now();
			auto& state = t_zoneState;
			zoneNs[state.current] += ToNs(now - state.last);
			state.current = m_previous;
			state.last = now;
		}

	private:
		static uint64_t ToNs(std::chrono::steady_clock::duration duration)
		{
			return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count());
		}
		int m_previous = ZONE_NONE;
	};

	//Guest side EE idle detection (in EE cycles): how much of the PS2 CPU time
	//the game spent in a detected idle loop
	inline std::atomic<uint64_t> eeGuestIdleTicks{0};
	inline std::atomic<uint64_t> eeGuestTotalTicks{0};

	//EE code cache activity
	inline std::atomic<uint64_t> eeWriteFaults{0};   //Writes to write-protected (code) pages
	inline std::atomic<uint64_t> eeBlocksCreated{0}; //Blocks (re)created after invalidation
	inline std::atomic<uint64_t> eeBlocksCompiled{0}; //Blocks actually compiled (not found in cache)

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
