#include "../src/kern_slpc_boost_policy.hpp"
#include <cassert>
#include <cstdio>
#include <cstdint>

using namespace XEGUCSlpcBoost;

int main() {
	// Defaults and clamping mirror the SLPC min/max sysctls.
	Bounds def = resolveBounds(100, 1250, -1, -1);
	assert(def.minMhz == 100 && def.maxMhz == 1250 && def.boostMhz == 1250);
	Bounds user = resolveBounds(100, 1250, 300, 1000);
	assert(user.minMhz == 300 && user.maxMhz == 1000 && user.boostMhz == 1000);
	Bounds zeroReq = resolveBounds(100, 1250, 0, 0);
	assert(zeroReq.minMhz == 100 && zeroReq.maxMhz == 1250 && zeroReq.boostMhz == 1250);
	Bounds clampedLow = resolveBounds(100, 1250, 50, 50);
	assert(clampedLow.minMhz == 100 && clampedLow.maxMhz == 100 && clampedLow.boostMhz == 100);
	Bounds crossed = resolveBounds(100, 1250, 900, 500);
	assert(crossed.maxMhz == 500 && crossed.minMhz == 500 && crossed.boostMhz == 500);
	Bounds high = resolveBounds(100, 1250, 1500, 2000);
	assert(high.maxMhz == 1250 && high.minMhz == 1250 && high.boostMhz == 1250);
	Bounds invalid = resolveBounds(0, 1250, -1, -1);
	assert(invalid.minMhz == 0 && invalid.maxMhz == 0 && invalid.boostMhz == 0);

	// Hold window: boost stays active until deadline, then expires; zero disables it.
	const uint64_t t0 = 1000000000ULL;
	assert(deadlineNs(t0, 250) == t0 + 250000000ULL);
	assert(deadlineNs(t0, 0) == 0);
	assert(!holdExpired(t0, deadlineNs(t0, 250)));
	assert(!holdExpired(t0 + 249999999ULL, deadlineNs(t0, 250)));
	assert(holdExpired(t0 + 250000000ULL, deadlineNs(t0, 250)));
	assert(holdExpired(t0 + 900000000ULL, deadlineNs(t0, 250)));
	assert(holdExpired(t0, 0));
	// Overflow guard returns a non-expired ceiling rather than wrapping.
	assert(deadlineNs(~0ULL - 10, 250) == ~0ULL);
	assert(!holdExpired(~0ULL - 20, deadlineNs(~0ULL - 20, 250)));

	// Attempt gating: enabled, SLPC running, GuC not dead, and backoff elapsed.
	assert(canAttempt(250, true, false, t0, 0));
	assert(!canAttempt(0, true, false, t0, 0));
	assert(!canAttempt(250, false, false, t0, 0));
	assert(!canAttempt(250, true, true, t0, 0));
	assert(!canAttempt(250, true, false, t0, t0 + 100));
	assert(canAttempt(250, true, false, t0 + 100, t0 + 100));
	assert(retryAt(t0) == t0 + 100000000ULL);
	assert(retryAt(~0ULL - 10) == ~0ULL);

	std::puts("PASS test_slpc_boost: bounds clamp, hold deadline/expiry, zero disable, attempt gating/backoff");
	return 0;
}
