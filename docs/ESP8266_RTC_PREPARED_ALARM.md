# Prepared RTC comparator event: explicit approximation

Current application status: source `bd6b73e239` passes the complete unchanged
SDK Hello World cycle, including eleven +/-2% virtual delays and normal ROM
re-entry/second greeting; see the [current checklist](ESP8266_HELLO_WORLD_STATUS.md).
The earlier component/trace checkpoints below retain their original limits;
analog/PLL behavior remains explicitly approximate and is not silicon-qualified.

Source `22786a5a4b` passed 43 C tests, the retained 252-transfer SPI matrix
and seventeen controller cases. Stock SDK04 Trace25 then completed eleven
internal-I2C operations after passing `0x60000d40`, but remained in
`pm_wait4wakeup` without a greeting or unsupported MMIO. Trace24 is preserved
as an earlier 0.2-second diagnostic that stopped before this path.

Trace26 uses the same qualified QEMU, original ROM and readonly SDK04 image.
The only controller change (`477482fccf`) reads RTC words after stopping the
CPU. Its collected values are:

| Address | Value | Meaning in our current model |
| --- | --- | --- |
| `0x60000704` | 3464 | Absolute alarm target. |
| `0x60000708` | `0x00100000` | Request remains active. |
| `0x60000718` | `0x00000808` | Timer source selected, previous timer cause retained. |
| `0x6000071c` | 19630 | Counter has passed the alarm target. |
| `0x60000720` / `0x60000728` | 0 / 0 | Interrupt masked; no pending cause for the SDK's poll. |

The unchanged SDK's `pm_set_sleep_cycles` reads the counter, adds its
argument and writes the alarm. `change_bbpll160_sleep` passes 3 and performs
the reviewed I2C operations before setting the request. In this model the
equality passes during that preparation, while the request-only comparator
would next match after a full 32-bit wrap. This establishes a model/software
timing incompatibility, not the physical ESP8266 solution.

The actual SDK table dispatches its IRAM replacements named
`rom_i2c_writeReg` (`0x4010424c`) and `rom_i2c_writeReg_Mask`
(`0x401042d8`); they are distinct from the mask-ROM entry points. The retained
ELF disassembly shows locking and the same command-packing/busy interface.
The earlier ROM listing remains an independent interface oracle, not proof
that every SDK I2C operation executes mask-ROM instructions.

## Candidate policy, not verified silicon

With `rtc-power-approx=on` only, writing a new alarm starts an always-on
equality comparator even before a request. Its real virtual-time expiration
latches one prepared event. This causes **no IRQ, power transition or ready
state** until an eligible timer request is made. Then the event is consumed
once and the existing sampled restoration interval still runs. It does not
change the CPU clock or generate a PLL calibration/lock bit.

A new alarm discards the old event. Explicit cancellation of an active
request and the first winning wake source discard it too. Digital reset
retains this always-on state, consistent with the existing modeled RTC
domain. These latch, cancellation and retention rules are our assumptions.
An alarm initially programmed in the past still waits for wrap: the model
does not invent an elapsed event or make a polling read produce readiness.
Strict/default mode keeps the prior request-only equality comparator.

Source `5a1cb285d2` passed [Build01](validation/esp8266-rtc-prepared-build01-20261228.json)
and [Smoke01](validation/esp8266-rtc-prepared-smoke01-20261228.json): 46 C
tests, 252 SPI reads and seventeen controller cases. Checks cover strict/opt-in
separation, exact preparation boundary, no premature IRQ, digital retention,
restoration delay, one-time consumption, cancellation, reprogramming and a
complete 32-bit wrap for an alarm initially programmed in the past.

[Trace27](validation/esp8266-rom-trace27-20261228.json) observes equality at
3464, consumes it at 3465 and completes the configured 256-tick recovery at 3721.
The readonly flash policy then rejects the actual ROM page-program command.
[Trace28](validation/esp8266-rom-trace28-20261228.json) uses a fresh private
writable output copy, but its one-second host window ends with no file change.
[Trace29](validation/esp8266-rom-trace29-20261228.json), separately frozen at
two seconds with another fresh copy, changes only sector `0x9000` and first
faults reading `0x3ff21014`, PC `0x40102b55`, `wDev_MacTimSetFunc` +0x9.
Its prepared event 3463 is consumed at 3464 and restoration completes at 3720.
All Jobs closed naturally, every immutable pin stayed unchanged and no actor
remains. These are software/model observations, not physical PLL validation.
Full Hello World, complete NVS/backup-MAC initialization, timing/countdown,
application restart and yoRadio remain open. Next review the actual WDEV
timer function and register contract before implementing that private subset.
