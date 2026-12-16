// XeGuC SLPC submission boost policy (pure decisions; testable without kernel headers).
//
// The GuC SLPC governor only sees utilization. On-demand RPn-RP0 scaling therefore
// ramps reactively after idle, which adds burst/first-frame latency. This policy
// supplies Linux's waitboost idea with a short idle hold: while GPU work is being
// submitted, the effective SLPC minimum is raised to the current maximum (RP0 or
// the live user cap); after no submissions for holdMs it returns to the user's
// on-demand minimum (RPn). Zero holdMs disables boosting; idle RC6 remains 0 MHz.
#pragma once
#include <stdint.h>

namespace XEGUCSlpcBoost {
constexpr uint32_t kDefaultHoldMs = 250; // covers <=4 fps interactions without thrash
constexpr uint32_t kMaxHoldMs = 5000;
constexpr uint32_t kTimerMs = 20;
constexpr uint64_t kRetryNs = 100000000ULL; // 100 ms backoff after a failed H2G set

struct Bounds {
	uint32_t minMhz;   // effective user minimum (RPn..max)
	uint32_t maxMhz;   // effective user maximum (RPn..RP0)
	uint32_t boostMhz; // active-boost minimum: use the full effective ceiling
};

// Mirrors g15SlpcStart()/g15SlpcApplyLimits() clamping for the live slpc min/max request.
inline Bounds resolveBounds(uint32_t rpn, uint32_t rp0, int32_t reqMin, int32_t reqMax) {
	Bounds b { 0, 0, 0 };
	if (!rpn || !rp0 || rpn > rp0)
		return b;
	uint32_t maxMhz = reqMax <= 0 ? rp0 : static_cast<uint32_t>(reqMax);
	if (maxMhz < rpn) maxMhz = rpn;
	if (maxMhz > rp0) maxMhz = rp0;
	uint32_t minMhz = reqMin <= 0 ? rpn : static_cast<uint32_t>(reqMin);
	if (minMhz < rpn) minMhz = rpn;
	if (minMhz > maxMhz) minMhz = maxMhz;
	b.minMhz = minMhz;
	b.maxMhz = maxMhz;
	b.boostMhz = maxMhz;
	return b;
}

inline uint64_t deadlineNs(uint64_t nowNs, uint32_t holdMs) {
	if (!holdMs)
		return 0;
	const uint64_t add = static_cast<uint64_t>(holdMs) * 1000000ULL;
	if (nowNs > ~0ULL - add)
		return ~0ULL;
	return nowNs + add;
}

inline bool holdExpired(uint64_t nowNs, uint64_t deadline) {
	return deadline == 0 || nowNs >= deadline;
}

inline bool canAttempt(uint32_t holdMs, bool slpcRunning, bool slpcDead, uint64_t nowNs, uint64_t retryAtNs) {
	return holdMs > 0 && slpcRunning && !slpcDead && nowNs >= retryAtNs;
}

inline uint64_t retryAt(uint64_t nowNs) {
	if (nowNs > ~0ULL - kRetryNs)
		return ~0ULL;
	return nowNs + kRetryNs;
}
} // namespace XEGUCSlpcBoost
