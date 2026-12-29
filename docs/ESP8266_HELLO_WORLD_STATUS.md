# Stock ESP8266 SDK Hello World: acceptance and remaining work

Current source `bd6b73e239` completes the unchanged official SDK Hello World
cycle: greeting, all eleven +/-2% delays, application-requested ROM re-entry
and a second greeting. The [collected result](validation/esp8266-sdk-restart-20261229.json)
records a maximum virtual-delay error of **0.039983%**, 57 C tests, 252 SPI
transfers, 58 focused CPU cases and fresh fourteen-controller ESP8266/ESP32/C3/S3
compatibility. See the [restart contract and limits](ESP8266_RESTART.md).

The SDK uses the explicit approximation options and deterministic `sleep=off`
profile. No ROM/SDK patch, injected host reset or installed-runtime replacement
was used. Physical oscillator/PLL/instruction-cycle calibration, Wi-Fi and
our yoRadio remain open. The old +/-3% negative, +/-10% reassessment and all
first failures below retain their original meaning and immutable evidence.

## Historical strict observation

Snapshot: 28 December 2026, qualified emulator source
`bdc47132ca6626336d42f11925ffb36e2b0006df`, observer
`caded86451d40d0e5a869ecda9df05e972877419`. Official SDK v3.4 remains
`89a3f254b63819035f65d9c5dcdae8864f1a6a8a`; its example/ROM/flash inputs are
unchanged. Runs explicitly select `rom-zero-clear=on,rtc-power-approx=on` and
write only a fresh private output flash copy. Strict defaults are unchanged.

| Milestone | Collected evidence |
| --- | --- |
| Actual ROM, QIO flash boot, partition table and five application segments | Observed; retained SPI/DIO/QIO matrix separately passes 252 transfers. |
| SDK/FreeRTOS scheduling and first greeting | **Observed:** unchanged SDK prints `Hello world!` and chip/flash information in [Trace31](validation/esp8266-rom-trace31-20261228.json). |
| RTC startup and analog I2C | Existing strict/opt-in component tests pass; real SDK executes the reviewed preparation/recovery sequence and eleven I2C operations. Analog/PLL policies remain unverified silicon approximations. |
| WDEV TSF0 and NMI | Four new component tests plus actual masked NMI/W1C/RFI3 fixture pass; no transmit/radio engine modeled. |
| Byte UART FIFO | New backend/loopback/RX/malformed-access case passes for both UARTs. Other registers remain word-only. |
| Writable NOR/cache and NVS path | Original image immutable; only NVS sector 0x9000 changes in private output. This does not qualify every NVS/backup-MAC workflow. |
| Countdown text 10..0 and `Restarting now.` | **Observed** in [cycle01](validation/esp8266-sdk-hello-cycle01-20261228.json). |
| Eleven one-second guest delays | **NEGATIVE:** observed intervals approximately 1.05..1.13 s fail the frozen +/-30ms guest-time criterion. No tolerance was relaxed. |
| Application `esp_restart()` and second greeting | **NEGATIVE:** first unsupported read DPORT 0x3ff00018 at PC 0x401049e9, `clockgate_watchdog`+0x9. Watchdog reboot/second app-load observed, second greeting absent within 18 s. |
| Physical ESP8266 reference | Complete repeated mask-ROM identity and unchanged SDK HelloWorld cycle passed; sanitized records are linked above. Raw captures/backups and fingerprints remain private. |
| Our ESP8266 yoRadio | Not launched; follows qualified complete SDK cycle and separately owned exact firmware handoff. |

The latest [51 C tests/252 SPI/seventeen cases](validation/esp8266-uart-byte-smoke01-20261228.json)
and [NMI test](validation/esp8266-uart-byte-nmi01-20261228.json) pass. The cycle
worker exits 1 for its actual acceptance failure, with natural Job closure 0,
no cleanup, unchanged inputs and no remaining actor. This is not full Hello
World acceptance, silicon accuracy, other-model integration or runtime promotion.

The [next finite steps](ESP8266_PLAN.md#next-finite-steps) separately cover the
DPORT watchdog/reset gate and the delay skew. Counts of tests/milestones are
not completion percentages. The material below preserves historical source
audits; their old unreached-greeting boundaries do not describe current status.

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

## Historical source audit before the first greeting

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
