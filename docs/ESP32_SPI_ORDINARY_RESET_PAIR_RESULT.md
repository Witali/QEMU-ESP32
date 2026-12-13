# Finite ordinary reset-policy comparison

2026-12-13: **both root-owned cases complete all three valid ordinary windows;
neither reproduces the SPI assertion**. Original observer, QEMU and controller
exit zero without timeout or cleanup error. No fatal snapshot or healthy-state
polling occurs. This is bounded non-reproduction, not a repair or stability
result. Both earlier ordinary control assertions remain failed and unexplained.

The [sanitized result receipt](validation/spi-ordinary-reset-pair-result-20261213.json)
binds the actual terminals, original ordinary reports, vectors, plans, source
and original failed reports. Root's metadata comparison SHA256 is
`ca1e7a89730532d946619e801bea8ee10ed1202e2ae4f64400485dde1db6ffcb`.
No executable work was repeated to record this result.

## Exact source and launch scope

Control source freeze: `8582c1f4e3202c3e70e7a1bba8280ca817e98f3e`.
Candidate source freeze: `d7e44c17cdb2b85a785bf45235789d6f73a28a60`.
Runtime source: `f177174be08ec91fffa630a49af20b0af126ae2e`.
The complete 5,416-byte worker body, ordinary observer, measurement, capture,
cleanup, reset-owner and typed-reader bodies remain identical between cases.
The candidate changes closed constants/case selection/preflight and its image.
The real control failure remains distinct from the labelled derived candidate
launch expectation; the actual candidate vector is now separately retained.

All 32 candidate and 22 historical control input pins rehash exactly. The
control uses its archived raw `7c24bf97...` adapter for this historical check,
not the later preflight extension. Actual vectors match after normalizing
only Flash, UART and QMP operands. Both use two CPUs, explicit single TCG,
icount shift3/align-off/sleep-off, compatibility native SDSPI, full music and
effects, host audio backend none, and `-no-reboot -action shutdown=pause`.
Bounds remain 180/190/15/5/10 seconds. No firmware, SDK or emulator model
changes are part of either observation.

Control ends at 14:20:44.939385 UTC; candidate at 14:28:38.467742 UTC.
Their 51.472173/56.783022 host seconds describe ownership only, not relative
performance. Each scene is one approximately 20-second guest capture per arm.

## Retained measurements

All arrows below are control to candidate. FPS counts completed LCD outputs;
work ends after present submission/audio join, before final color-DMA output.

| Scene | Completed FPS | Peak work, ms | Late LCD outputs | Peak FX voices |
| --- | --- | --- | --- | --- |
| Initial menu | 34.9774 -> 34.9676 | 21.015 -> 21.055 | 1 -> 1 | 0 -> 0 |
| Game | 31.6256 -> 31.7109 | 49.989 -> 47.255 | 343 -> 327 | 5 -> 5 |
| Returned menu | 19.5765 -> 20.3649 | 68.031 -> 63.893 | 392 -> 408 | 0 -> 3 |

Game completed FPS is 0.2698% higher; returned-menu FPS is 4.0273% higher in
these finite windows. Returned-menu FX and trajectories differ, so the latter
is not an exact codec effect. Lower observed work peaks do not imply all
output deadlines improved: returned-menu late LCD outputs increase.

Both arms' aggregate gates remain false for work within 28 ms, all 35-Hz LCD
deadlines and the 60% per-core task-occupancy limit. That occupancy excludes
interrupt work while IDLE executes. This does not qualify complete 28-ms
output, continuous audio, physical speed, full stacks or a universal codec
ranking. No defaults or board image are promoted.

## Diagnosis remains open

The original sleep-on menu failure and serial-no-sleep game failure both
precede this pair, frozen by PowerManga commits
`a27be180d84d96f331828542e985ea8addc7e319` and
`47b57e1e597f6321df1f926f33ec5c1951dae129`. These successes do not establish that reset policy prevents
the assertion or explain its cause. The fatal capture path is unexercised;
there is no new fault-owner, SPI-host or preceding-interleaving witness.
The prior post-panic/reset limitations remain in force. No further case,
source change, emulator fix or publication follows automatically. Raw UART,
full vectors and any private execution metadata remain local/ignored.
