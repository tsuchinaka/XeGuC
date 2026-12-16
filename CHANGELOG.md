# Changelog

All notable changes to XeGuC. Patch sites are for `AppleIntelTGLGraphics` 16.0.0 (WhateverXe Graphics package 0.4.4);
each one is checked byte for byte before it is used.

## [Unreleased]

### Changed (Tiger Lake-U G4, 9A78)
- SLPC now defaults to the full hardware on-demand range RPn–RP0 (100–1250 MHz on UHD G4) instead of a fixed 650 MHz (`-wex-pmg4`) or 350 MHz floor; `xeguc-slpc-min` still overrides explicitly. Idle still gates to 0 MHz in RC6, and the active clock ramps with load.
- SLPC initialization now also sends the parameters Linux programs in `intel_guc_slpc_enable()`: dynamic media ratio mode (24=0), compute optimized strategy (26=1), and base power profile (27=0). Responses are published in `G15Guc70SlpcOpt` / `debug.g15g70slpc_opt_info`; failures are counted without blocking SLPC start.

### Added (Tiger Lake-U G4, 9A78)
- Submission-driven SLPC boost with idle hold (Linux waitboost + hysteresis). On the idle→active submission edge XeGuC raises SLPC's minimum to the effective maximum (RP0 or the live user cap), refreshes a hold deadline on further submissions, and restores the user minimum (RPn) after `debug.g15g70gt_boost_ms` milliseconds without submissions (default 250, 0 disables, `-xeguc-noslpcboost` or boot-arg `xeguc-slpc-holdms=N`). The 20 ms timer never pins idle: RC6 still gates to 0 MHz, and no fixed active floor or profile is added. Live counters in `debug.g15g70gt_boost_info` and `G15Guc70Boost`; failed H2G calls back off for 100 ms. A policy test (`tests/test_slpc_boost.cpp`) pins bounds clamping, hold expiry, zero-disable, and attempt/backoff rules.
- `-xeguc-pg` now persists the Linux `intel_rc6.c` G4 power-gating mask `0x1F` (`PG_ENABLE` 0xA210: render|media|sampler|VCS0 HCP|VCS0 MFX) instead of `0x1E`, which left the render domain ungated. Media (0xA0C4) and render (0xA0C8) idle hysteresis now follow Linux at 60 instead of a media-only 0x19. Verified against the live Linux `xe` capture on the HP 240 G8 (render power gating enabled, gate down at idle).

## [0.2.0-beta.2] - 2026-12-13

Same reference system. Tested on scheduler 3 with the WhateverXe Graphics G15 layer (`g15` branch, compute SBA fixes):
ten Vision jobs at once for 13 min, and five Vision jobs + 4K video in Safari + Prime Video in Chrome, with 0 CAT,
0 context resets, 0 recoveries and 0 stalls.

### Fixed (scheduler 3)
- Held work is no longer merged when one context holds more than 512 segments: segments now come from a shared pool
  (4096 blocks of 64). Merging mixed the wait of one submission with the write of another and built false cycles in the
  queue (panic with the engines idle). Held-context table 256 -> 1024. Counters in `G15M3Seg`.
- After a GuC recovery, a mode-set or deregister refused for a context the GuC no longer knows is counted
  (`G15M3H2GTol`) instead of panicking; `-xeguc-h2gstrict` restores the panic.
- GuC preemption timeout defaults to 5 s on scheduler 3 (was 640 ms; Linux Xe uses 7.5 s on compute engines). Long
  compute walkers were reset (CONTEXT_RESET and ENGINE_FAILURE without any CAT). `wexg15gucpt=<us>` still overrides it.

### Added
- On a CAT error, the batch being executed is read through the context's page tables and the last STATE_BASE_ADDRESS,
  interface-descriptor load, walker and VFE before it are kept, with the base or address that falls in the freed
  mapping (`G15Guc70CatBb` and the panic text). Diagnostics only.

## [0.2.0-beta] - 2026-12-12

Branch `modo3-oficial`. Same reference system (macOS 26.7.3 25G342, i5-13450HX, UHD 0xA78B); `XeGuCFirmware.kext` unchanged.

### Added
- Scheduler 3 (Apple's `IGGuC`) on GuC 70, opt-in with `-xeguc-modo3` (needs WhateverXe `modo3-oficial`): host FIFO per stamp
  index with no out-of-order exits (256 held contexts), end-of-context wait before render submissions (on by default in
  scheduler 3, 2 ms), 250 ms watchdog that re-enables a context left stalled on an idle engine, `clflush` before reading the
  stamp slot. Counters in `G15Guc70M3`, `G15M3Vigia`, `debug.g15g70fin_info`.
- Panic text for scheduler 3 hangs (`xeguc-modo3-panicn=N`, off by default): held queue with each wait, engine state after
  forcewake, last CAT errors with the page owner and `0x20E4`.

## [0.1.1] - 2026-12-09

Reference binaries for macOS 26.7.3 (25G342), tested on an i5-13450HX (UHD 0xA78B). `XeGuCFirmware.kext` is unchanged
(still 0.1.0, same `tgl_guc_70.bin`); only `XeGuC.kext` changes.

### Added
- fastv8h (by moliyu, WhateverXe#294): the v8h serialisation lets a context run straight through when it waits on its own
  earlier stamp (FIFO within one ring), coalesces pump passes, and wakes held work from `signalStampUpdate` (GPU
  completion) instead of only the 1 ms timer. One more Lilu route. Counters in `G15Guc70V8hFast`, route state in
  `G15Guc70SigPatch`; `-xeguc-no-fastv8h` turns it off.

### Fixed
- Step 7 recovery loop when the hung context sits at `RING_HEAD == RING_TAIL` (trailing `PIPE_CONTROL`/POCS, CAT error,
  `ENGINE_FAILURE` 31-32 times, then the "recuperacao em laco" panic) (by moliyu, WhateverXe#294): `RING_CTL` and
  `RESET_CTL` are read before the reset to find the guilty context; it, and an already banned context that is guilty
  again, is discarded instead of being resubmitted. No new Lilu route. Counters in `G15Guc70E7HtFix`;
  `-xeguc-no-e7htfix` turns it off.
- Watchdog false panic "GuC saiu do READY (c000)" (WhateverXe#294, reported by moliyu): `GUC_STATUS` (0xC000) is in the
  FORCEWAKE_GT domain, and read without forcewake it can catch a GuC RC6 transition (UKERNEL 0x01) on a healthy GPU.
  A non-READY raw read is now confirmed with forcewake GT (own bit 8) for up to 20 ms; a confirmed non-READY GuC goes to
  full recovery instead of a panic (panic only with `-wex-g15-guc70-hangpanic`). The 3 s post-wake check uses the same
  confirmation. Counters in `G15GucC000Fix` (transient, confirmed); `-xeguc-no-c000fix` restores the old behaviour.

## [0.1.0] - 2026-12-05

First public version. Reference binaries for macOS 26.7.3 (25G342), tested on an i5-13450HX (UHD 0xA78B).

### Added
- GuC 70 in place of Apple's GuC 33 (firmware from `XeGuCFirmware.kext`, Intel's `tgl_guc_70.bin` 70.49.5).
- GuC 70 interface: ADS (with engine register save/restore and capture lists), CT buffers, context registration and
  submission, completion and interrupts, workarounds, engine reset/recovery, sleep/wake.
- SLPC (GPU frequency by the firmware), GuC RC6 and media power gating (render not gated), on by default.
- No boot-args needed; WhateverXe (with XeGuC support) enters firmware mode when it sees XeGuC.
