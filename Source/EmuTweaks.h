#pragma once

#include <atomic>

//Runtime switches for experimental speed tweaks (set by the UI)
namespace EmuTweaks
{
	//When true, EE code pages are not write-protected. Self-modifying code is then no longer
	//detected through page faults (same behavior as the tvOS build). Faster on platforms where
	//page faults are expensive (iOS: 16KB pages + Mach exception round trips).
	inline std::atomic<bool> eeCodeProtectionDisabled{false};
}
