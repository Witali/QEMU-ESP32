# Stock ESP8266 SDK Hello World: remaining-work checklist

Snapshot: 28 December 2026, emulator source
`5a1cb285d2d7d8eb98b6f8497c7ce0091d927298`, collected Trace29 with
explicit `rom-zero-clear=on,rtc-power-approx=on` experiments and a new private
writable output flash copy. The supplied SDK04 image remains immutable.
Official SDK v3.4 source remains `89a3f254b63819035f65d9c5dcdae8864f1a6a8a`;
the Hello World example and SDK04 flash image are unchanged.

| Milestone | Current evidence |
| --- | --- |
| Real ROM execution and flash boot | Observed. |
| SPI/QIO application-image read, partition table and five segments | Observed; SPI/DIO/QIO functional matrix separately passed 252 transfers. |
| Application startup and first FreeRTOS software IRQ7 | Observed. |
| RTC counter and timed wake comparator | Component tests passed, including virtual-time boundaries, wrap and reset retention. |
| RTC GPIO16 manual profile | Component tests passed for pad selection, output/input/enable and digital/watchdog retention; the known SDK reset helper has now traversed this stage; physical pad behavior remains unqualified. |
| RTC 0x740/744 approximate profiles | Explicit opt-in policies passed component tests; actual SDK preparation writes now pass. This is our interpretation, not verified analog hardware. |
| GPIO wake source | GPIO0..15 bit10 and low/high modes route actual logical pad levels to RTC source4; component tests cover masks, IRQ/cause, arbitration and recovery. SDK selected it but did not exercise a pad event. |
| RTC reset profiles and restoration | Known approximate analog/pad reset profiles passed component tests; actual SDK traversed the helper and two recoveries of 300 and 556 RTC ticks. No physical PLL/RF timing claim. |
| Internal analog I2C and short PLL-path RTC request | Eleven real SDK byte operations observed; the opt-in prepared equality event and 256-tick recovery now complete. This is a bounded approximation, not physical PLL calibration. |
| Remaining WDEV startup | **Current first fault:** read `0x3ff21014`, PC `0x40102b55`, `wDev_MacTimSetFunc` +0x9. Review the actual timer/register contract next. |
| Writable NOR and coherent data/instruction cache | Component foundation passed: dedicated/USER program and erase, persistence and actual TCG execution after guest cache flush. Explicit opt-in; readonly default retained. |
| Required NVS initialization and backup-MAC storage | Trace29 changed only sector `0x9000` in a private output copy. Full NVS/backup-MAC initialization remains unverified; the original image is unchanged. |
| Legacy watchdog timer/IRQ8/reset | Component foundation passed: two timed stages, feeding, DPORT gate, actual LX106 handler/RFE, QEMU action policy and retained RTC cause/storage. |
| SDK watchdog use | Real SDK panic recovery reboots through ROM with cause4; the complete normal watchdog/task lifecycle remains unverified. |
| First `Hello world!` | Not observed. |
| Chip/flash information and countdown 10..0 using `vTaskDelay` | Not observed; scheduling and delay timing still need actual guest verification. |
| Guest `esp_restart()` and a second greeting | Not observed; the real SDK RF/clock/reset path still needs qualification. |

This is a sequence of gates, not a percentage. Device work behind different
gates varies greatly. Forty-six passing C tests are regression evidence,
their count does not measure the remaining work for the complete SDK task.

## Current analog/RTC qualification

Source `5a1cb285d2` passed [46 C tests and retained regressions](validation/esp8266-rtc-prepared-smoke01-20261228.json),
including exact prepared-event boundaries, cancellation, retention, restoration
and 32-bit wrap. [Trace29](validation/esp8266-rom-trace29-20261228.json) passes
the old SAR/PLL path and reaches the WDEV timer read after private-copy flash
activity. Zero greetings are observed. All owners collected natural final 0;
no actor remains. This does not qualify the complete application, physical
analog timing, other chip models or installed/consumer runtimes.

## Historical RTC checkpoints

The human has subsequently authorized an explicitly labeled approximation.
The opt-in `rtc-power-approx` model adds profile behavior for 0x740/744
while retaining the strict default. Its current 39 C tests, retained
252-transfer SPI matrix and seventeen controller cases passed. Trace21 passed
preparation and first faulted at 0x60000700. Trace22 adds the clock-profile
approximation and executes the real SDK comparator/restore/poll sequence.
Trace23 passes GPIO selection and the known reset-tail profiles, then first
stops at the SAR clock read in `rtc_init_clk`, before NVS or the greeting.
Physical PLL time remains unqualified. The earlier strict Trace20 remains
historical evidence below.
See the [model policy](ESP8266_RTC_REGISTER_RESEARCH.md#next-usable-evidence).

The unchanged SDK image reaches the same first RTC fault in Trace18, Trace19
and Trace20, after separately qualified flash, watchdog and GPIO16 changes.
The latest read-only scan of fifteen SDK archives adds another software use:
`system_deep_sleep_instant` writes `0xffffffff` to `0x60000740` and `0x20` to
`0x60000744`, whereas the normal startup helper writes zero to both. Those
values do not establish field masks, reset/readback semantics or power/clock
effects. The debug archive supplies the same object without field types.

Silicon-based qualification requires an independent description of those RTC
effects, or sufficient observations from an owned ESP8266 under a separately
authorized, coordinated physical test. A reset-value dump alone is insufficient.
No board access follows from asking whether a board is available. The current
strict default keeps these words unsupported; adding generic storage or ready values
would not qualify the unchanged SDK startup.

The actual RTOS SDK `esp_timer_get_time()` uses `CCOUNT` and the accumulated
OS time; its timer callbacks use FreeRTOS timers. Adding FRC2 would not remove
this RTC fault. [The contract audit](validation/esp8266-rtc-contract-blocker-20261227.json)
binds the three collected traces, archive hashes and additional disassembly.
No compiler, VM or physical test was started for this audit. First greeting,
countdown, application restart and yoRadio remain unachieved.

The [28 December source/function review](ESP8266_RTC_REGISTER_RESEARCH.md)
checks five emulator implementations and derives additional SDK profile
associations. No independent power/clock implementation was found in those
sources; the first RTC startup boundary remains unresolved.

## Exact path still before the first greeting

The linked `user_init_entry` at `0x40210934` and the source/config agree:

```text
esp_phy_init_clk()       <-- currently inside rtc_init / RTC reset helper
base_gpio_init()
esp_mac_init()
esp_reset_reason_init()
esp_task_wdt_init()
esp_pthread_init()
app_main()               <-- first statement prints Hello world!
```

There are five service calls after the current `esp_phy_init_clk` call, before
`app_main`. This is a count of C calls, not five missing devices or five
patches. Some interfaces are already partly implemented, but these exact
guest paths have not been reached. The configuration enables reset-reason
support and the 15-second task watchdog, selects CPU80MHz and disables fast
boot. No SDK options are changed to bypass these calls.

Three dependency groups are known before the greeting. The writable-flash
and watchdog components are now qualified; their full SDK startup use remains
to be checked:

1. Finish the RTC/analog clock and power-configuration contract around the
   current fault. The counter, absolute alarm and timed event are now present;
   they do not establish the still-unknown power-domain fields.
   [The full RTC startup-write map](ESP8266_RTC_BRINGUP.md) identifies later
   configuration, GPIO-wake and pad boundaries as well;740 is not assumed to
   be the last missing word. The documented GPIO16 manual subset is now
   component-qualified without acknowledging the surrounding unknown words.
2. Qualify actual NVS use of the implemented NOR program/erase/cache workflow.
   `esp_mac_init()` calls `nvs_flash_init()` and stores backup data through
   `nvs_open(..., NVS_READWRITE)`, `nvs_set_blob()` and `nvs_commit()` when no
   backup exists. All 24,576 bytes of this exact image's NVS partition at
   `0x9000` are erased. Opt-in `-machine esp8266,flash-writable=on` now permits
   real NOR program/erase and refreshes the CPU cache on guest flush/enable.
   Component tests verify WEL, NOR AND/page wrap, erase alignment, persistence,
   readonly defaults and real TCG execution returning 7/7/3 before program,
   before flush and after flush. Use a fresh writable output copy for the SDK;
   preserve the original image. Preseeding NVS or skipping the SDK call would
   not qualify it. Hardware write latency/power-fail behavior remains outside
   this functional component scope.
3. Qualify the enabled `esp_task_wdt_init()` and remaining GPIO/reset-reason/
   pthread startup interfaces with the actual guest. The linked
   function accesses `0x60000900/904/908/914`, configures the existing DPORT
   watchdog gate and installs CPU IRQ8. Mode0 now has two real virtual-time
   intervals, feeding, gated IRQ8 and reset, with a real LX106 exception/
   acknowledgement/RFE test. Trace19 also observes SDK panic recovery into
   ROM with hardware cause4. That recovery does not qualify the ordinary
   startup call or the example's later `esp_restart()` path. Other response
   modes/counter/live period changes remain explicitly unsupported.

After the first greeting, chip/flash information, all eleven delayed countdown
lines and guest restart remain separate checks. The linked `esp_restart()`
includes power/RF/PLL and reset-entry work; reaching `Restarting now.` or
issuing a host QMP reset does not prove that path. New peripheral dependencies
may become visible as these paths execute. Exact time/patch-count estimates
are not supported by the current evidence.

## Repeatable progress report

[The passive reporter](../tools/report_esp8266_sdk_progress.py) reads an already
collected trace, validates frozen input/evidence hashes and records observed
milestones, greeting/countdown values and the first rejected MMIO address.
It does not start a compiler/VM or declare delay/reset acceptance. Use a fresh
output filename, preserving every earlier result:

```text
python -B tools/report_esp8266_sdk_progress.py --case .build/esp8266-rom-trace20 --out .build/esp8266-rom-trace20/progress-next.json
```

Actual historical checks identify the changing first fault correctly:
Trace13 `0x3ff00000`, Trace15 `0x60000724`, Trace17..20 `0x60000740`, and
Trace21 `0x60000700`, Trace22 `0x60000718` and Trace23 `0x60000d40` with the approximation explicitly
enabled. Each newly
collected stock trace should update this checklist and save another report.

[Source/config/function-address audit](validation/esp8266-hello-path-review-20261227.json),
[current trace](validation/esp8266-rom-trace20-20261227.json),
[RTC GPIO16 results](validation/esp8266-rtc-gpio-smoke01-20261227.json),
[watchdog results](validation/esp8266-wdt-smoke02-20261227.json),
[writable-flash results](validation/esp8266-flash-write-smoke02-20261227.json),
[RTC regression results](validation/esp8266-rtc-timer-smoke01-20261227.json)
and [full forward plan](ESP8266_PLAN.md) retain the exact evidence and limits.
The complete yoRadio objective, existing-model compatibility/integration
regressions and installed/consumer-runtime protection remain unchanged.
