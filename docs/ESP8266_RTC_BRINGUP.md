# ESP8266 RTC startup register contract

Current application status: source `bd6b73e239` passes the complete unchanged
SDK Hello World cycle, including eleven +/-2% virtual delays and normal ROM
re-entry/second greeting; see the [current checklist](ESP8266_HELLO_WORLD_STATUS.md).
The earlier component/trace checkpoints below retain their original limits;
analog/PLL behavior remains explicitly approximate and is not silicon-qualified.

Historical source `5a1cb285d2`: [46 C tests and retained regressions](validation/esp8266-rtc-prepared-smoke01-20261228.json)
pass. The [prepared comparator policy](ESP8266_RTC_PREPARED_ALARM.md) preserves
an actual equality event during SDK PLL preparation only in the explicit
approximation. [Trace29](validation/esp8266-rom-trace29-20261228.json) completes
the short request and 256-tick recovery, changes only NVS sector 0x9000 in a
new private flash output copy, then first faults at `0x3ff21014`,
`wDev_MacTimSetFunc` +0x9. No greeting/full NVS/silicon qualification is claimed.
The older checkpoints below preserve their actual results and limitations.

Previous source `70609b9402a0`: [39 C tests and retained regressions](validation/esp8266-rtc-gpio-wake-smoke01-20261228.json)
passed for actual logical GPIO wake routing and the explicit known analog/pad
profile approximation. [Trace23](validation/esp8266-rom-trace23-20261228.json)
executes the reset helper, selects GPIO wake and completes two recoveries
of 300/556 RTC ticks, then first reads unsupported 0x60000d40 at PC 0x40229616
in `rtc_init_clk`. Actual pad events remain component evidence, and physical
analog/PLL timing and the complete SDK application remain unqualified.

Earlier 28 December checkpoint: source `c79c8faa8f00` and
[Trace22](validation/esp8266-rom-trace22-20261228.json) execute the SDK's timed
RTC wake with the explicit approximation. Comparator 1606 is followed by
clock ready at 1906, exactly the configured 300 RTC ticks. The next first fault
is write 4 at 0x60000718, PC 0x4022824b, GPIO wake selection in the reset tail.
[35 C tests and retained regressions](validation/esp8266-rtc-clock-approx-smoke01-20261228.json)
passed. Counter units/PLL recovery remain declared model assumptions, not
physical timing. The older checkpoints below retain their original limits.

28 December update: source `89499ad4e28e` adds an explicitly requested,
opt-in approximation for 0x740/744, documented as our interpretation rather
than silicon behavior. [Component qualification](validation/esp8266-rtc-power-approx-smoke01-20261228.json)
passed 33 C tests, 252 SPI transfers and seventeen controller cases.
[Trace21](validation/esp8266-rom-trace21-20261228.json), with the approximation
selected, passes those two preparation writes and first rejects 0x60000700,
PC0x40228166. The timed profile transition is still component evidence; the
SDK has not reached its sleep request. The original strict snapshot and
unresolved hardware descriptions below are retained as historical evidence.

Snapshot: 27 December 2026, emulator source `79adac8c6244`, unchanged SDK
v3.4 `89a3f254b638` and SDK04 Hello World ELF. Trace20 first rejects write32
zero at `0x60000740`, PC
`0x4022814b`. This map describes the subsequent software sequence, not
observed execution past that fault or a hardware specification for unknown
fields. Full Hello World/yoRadio acceptance remains unchanged.

## Source-bound sequence

`rtc_init` calls `sleep_reset_analog_rtcreg_8266`. That helper clears RTC
interrupts, calls `sleep_opt_bb_on_8266`, selects timer wake, configures PLL/
crystal waits, sets the absolute alarm to counter+1000, sets request bit20
and polls the low two interrupt-status bits in `pm_wait4wakeup`. Real virtual
counter/timer/IRQ behavior is present; the preceding analog configuration is
not. The BB-on helper writes zero to `0x740/744`, a revision-dependent profile
to `0x700` and zero to `0x710` (addresses below use prefix `0x60000`).

If the timed request completes, the straight-line tail performs these writes:

| Address | Value | Model contract / remaining work |
| --- | --- | --- |
| `0x60000700` | `0x0019c06a` | Known profile/readback in the explicit approximation; physical fields unknown. |
| `0x60000704` | `0x00000fff` | Absolute alarm register present. |
| `0x60000708` | `0` | Cancel timer request; supported. |
| `0x6000070c` | `0x000640c8` | Approximate two 12-bit wait counts in RTC ticks, sampled per request; not silicon timing. |
| `0x60000710` | `0xf0000000` | Known profile/readback only; no PLL/CPU frequency effect claimed. |
| `0x60000718` | `4` | GPIO source selection implemented from actual low/high pad levels; cause/arbitration are model policies. |
| `0x60000720` | `0` | Corrected interrupt-enable word; supported. |
| `0x60000740/744` | `0` | Explicit approximate power profiles; silicon effects still unspecified. |
| `0x60000748` | `0x20302020` | Approximate sampled byte counts; physical fields unknown. |
| `0x6000074c` | `0x20500000` | Approximate sampled byte counts; pair adds 256 RTC ticks by our policy. |
| `0x60000758` | `0` | Approximate zero profile only. |
| `0x6000075c/760` | `7` | Known 0/7 profile/readback subset; no RF effect claim. |
| `0x60000764` | `0` | Approximate zero profile only. |
| `0x60000768/774` | `0` | Documented GPIO16 output/enable; component-qualified. |
| `0x60000780` | `0` | Approximate zero profile only; other values rejected. |
| `0x60000790` | `0` | Documented GPIO16 manual-control configuration; component-qualified. |
| `0x60000794/798/79c` | `0` | Approximate zero pad profile only; physical routing unknown. |
| `0x600007a0` | `0` | Documented GPIO16 pad configuration; component-qualified. |
| `0x600007a8` | `0` | Observed zero RTC-pad profile only; digital GPIO wake is a separate source. |
| `0x600007ac/7b0/7b4` | `0` | Approximate zero profiles only; no physical pad effect claim. |

These rows are gates of different complexity, not a completion percentage
or a patch-count estimate. Zero writes alone do not establish field effects,
reset values, readback or readiness. Unknown words are not generic storage.

## Additional library and public-source findings

The [28 December function/emulator review](ESP8266_RTC_REGISTER_RESEARCH.md)
adds an exact profile table: BB-off/BB-on select 4/0 for 0x744, and deep-sleep
preparation uses 0xffffffff/0x20 for 0x740/744. Five reviewed emulator source
implementations ignore or store these words and use a constant/forced-ready
RTC status; none establishes their power/clock effects. This narrows the
software use without supplying the missing hardware field contract.

Archive-only `sleep_opt_8266` writes zero to740, its argument to744 and
separate arguments to700/710. It was absent from the linked application,
which explains the earlier missing-symbol preparation negative. The full
`phy_sleep.o` and `rtc_clock.o` also identify writes in `pm_sleep_opt` and
`change_bbpll160_sleep`; they add no documented bit contract for740/744.
No debug sections supply field types. The original archives remain unchanged.

A further scan of fifteen SDK archives finds `system_deep_sleep_instant` in
`libcore.a` and its debug counterpart. The object is identical in both and
has no debug sections. Its instructions write `0xffffffff` to `0x60000740`
and `0x20` to `0x60000744`; ordinary startup writes zero to both. This rules
out treating the startup zero values as a complete specification. Neither
sequence establishes reserved-bit masks, readback, reset or power/clock
effects. The analog-init object adds no description of those fields.

[The additional contract audit](validation/esp8266-rtc-contract-blocker-20261227.json)
retains the exact input/output hashes and the unchanged first fault across
Trace18, Trace19 and Trace20. Further implementation at this gate needs
independent register behavior, rather than another guessed acknowledgement.

The archived [esp-rs SVD](https://github.com/esp-rs/esp8266/tree/3e531bf265a49d42d72fb3c9260db24bad41002e/svd)
base defines only RTC_STORE0 and RTC_STATE1. Its RTC patch adds GPIO16 words,
without field behavior, and marks the input word read-write. The official
SDK only reads that input and supplies its actual GPIO selection sequence;
the model follows that contract. The reviewed official Espressif SVD inventory
has no ESP8266 file. Neither another chip's names nor an SVD access label is
silicon evidence for this unknown power block. Code-index requests returned
HTTP429 and are retained as search negatives, without retries.

[Exact source hashes, commands, outputs and limits](validation/esp8266-rtc-gpio-source-review-20261227.json)
bind the SDK headers/driver, archive copies and public sources. No third-party
implementation code, binary firmware or tool was imported into the model.

## Manual GPIO16 subset

Official `gpio.c`, `gpio_struct.h` and `eagle_soc.h` identify output `0x768`,
enable `0x774`, input `0x78c`, configuration `0x790` and pad `0x7a0`. The SDK
selects mux function1 in bits0/1/6, clears configuration bit0, uses output/
enable bit0 and pulldown bit 3. GPIO16 cannot trigger GPIO interrupts.

The private RTC device implements those exact words. GPIO16 output and enable
are separate lines in `gpio16-drive` indices0/1; `gpio16-input` accepts an
external logical level, with a negative level releasing the driver. A selected
enabled output wins the logical sample; otherwise the external driver wins.
Released pads resolve low as an explicit model policy, without analog
contention, pull-strength or floating-voltage qualification. Pulldown is a
stored pad field. GPIO16 state is retained across modeled digital/watchdog
resets and starts zero in a fresh process, as declared RTC-domain policies.

Only manual configuration0 and pad functions0/1 are admitted. Other pad
functions, automatic sleep/reset routing, sleep-pulldown activation, unknown
bits and writes to the input fault without changing state. Reads of the input
in an unselected alternate function also fault. Nearby addresses are rejected;
this is not an acknowledgment of the other RTC initialization writes.

[Build01](validation/esp8266-rtc-gpio-build01-20261227.json) and
[Smoke01](validation/esp8266-rtc-gpio-smoke01-20261227.json) passed: 31 C
tests, 252 retained SPI read transfers and all seventeen controller cases.
GPIO16 direction/mux/sampling/invalid fields and fresh/digital/watchdog state
were checked. All pins stayed unchanged and Jobs closed naturally without
cleanup. [Trace20](validation/esp8266-rom-trace20-20261227.json) retains the
first740 fault and genuine SDK panic-watchdog return through ROM with cause4;
the new GPIO16 portion of SDK startup is still unvisited. No actor remains.

Resume the unknown power contract
before claiming complete RTC initialization, then actual NVS/task-watchdog
startup, greeting, delays and application restart. The broader objective and
existing-chip compatibility requirements remain active.
