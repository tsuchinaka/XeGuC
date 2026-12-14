// Host-testable sleep/wake policy for XeGuC -xeguc-modo3 (XeGuC #3 wake panic guard).
#ifndef XEGUC_KERN_M3O_WAKE_POLICY_HPP
#define XEGUC_KERN_M3O_WAKE_POLICY_HPP

#include <stdint.h>

namespace XEGUCM3oWake {

// GuC firmware status register 0xC000: bits 31:30 == 0x2 (0x80000000) means GuC uKernel is READY.
inline bool gucReadyFromStatus(uint32_t gucStatus) {
	return (gucStatus & 0xC0000000U) == 0x80000000U;
}

// Under -xeguc-modo3, IGGuC::loadFirmware() was replaced by g15M3oLoadFw() so Apple's GuC
// binary buffer was never initialized. Calling IGGuC::loadBinary(true) on wake panics with
// STATUS = 0x830000EC. Always skip Apple's loadBinary(true) in modo3 wake handling.
inline bool shouldSkipAppleLoadBinaryOnWake(bool modo3Active) {
	return modo3Active;
}

// Under -xeguc-modo3, Apple never reloads GuC on wake; GuC 70 is reloaded by g15E8Resync().
// If 0xC000 shows GuC is not READY after systemDidWake, schedule immediate 10 ms reload
// instead of waiting 3000 ms for Apple's unused reload window. Mode 4 retains 3000 ms.
inline uint32_t wakeResyncDelayMs(bool modo3Active, uint32_t gucStatus) {
	if (modo3Active && !gucReadyFromStatus(gucStatus)) return 10U;
	return 3000U;
}

} // namespace XEGUCM3oWake

#endif
