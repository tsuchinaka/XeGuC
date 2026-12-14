#include "../src/kern_m3o_wake_policy.hpp"
#include <cassert>
#include <cstdio>

using namespace XEGUCM3oWake;

int main() {
	// 1. GuC status register 0xC000 readiness detection (bits 31:30 == 0b10 -> 0x80000000).
	assert(gucReadyFromStatus(0x80000000U));
	assert(gucReadyFromStatus(0x830000ECU)); // READY bits + upper payload still counts as ready bit pattern
	assert(!gucReadyFromStatus(0x00000000U)); // Hardware reset / sleep state
	assert(!gucReadyFromStatus(0x40000000U));
	assert(!gucReadyFromStatus(0xC0000000U));
	assert(!gucReadyFromStatus(0xFFFFFFFFU)); // MMIO read error / powered down

	// 2. Wake loadBinary guard under -xeguc-modo3 (XeGuC #3).
	assert(shouldSkipAppleLoadBinaryOnWake(true));
	assert(!shouldSkipAppleLoadBinaryOnWake(false));

	// 3. Wake resync timing: immediate 10 ms reload under modo3 when 0xC000 is not READY;
	// preserve 3000 ms when READY or in Mode 4 (where Apple might reload firmware after systemDidWake).
	assert(wakeResyncDelayMs(true, 0x00000000U) == 10U);
	assert(wakeResyncDelayMs(true, 0x00000001U) == 10U);
	assert(wakeResyncDelayMs(true, 0xFFFFFFFFU) == 10U);
	assert(wakeResyncDelayMs(true, 0x80000000U) == 3000U);
	assert(wakeResyncDelayMs(false, 0x00000000U) == 3000U);
	assert(wakeResyncDelayMs(false, 0x80000000U) == 3000U);

	std::puts("PASS test_m3o_wake_policy: status decode, modo3 loadBinary wake skip, 10ms resync vs mode4 preservation");
	return 0;
}
