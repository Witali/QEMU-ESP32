# Prepared RTC comparator event: explicit approximation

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

This candidate is not yet compiled or executed. Its finite checks cover
strict/opt-in separation, exact preparation boundary, no premature IRQ,
digital retention, restoration delay, event consumption, cancellation and
reprogramming, followed by retained regressions and an unchanged SDK trace.
Full Hello World, timing/countdown/application restart and yoRadio remain open.
