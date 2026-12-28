# Stock ESP8266 SDK Hello World: remaining-work checklist

Snapshot: 27 December 2026, emulator source
`5385a7ea111ac16274c8f8656350e0e371609bd4`, collected Trace18;
test correction `3cfc50711b31109b95b3a8e81311659379c68642`.
Official SDK v3.4 source remains `89a3f254b63819035f65d9c5dcdae8864f1a6a8a`;
the Hello World example and SDK04 flash image are unchanged.

| Milestone | Current evidence |
| --- | --- |
| Real ROM execution and flash boot | Observed. |
| SPI/QIO application-image read, partition table and five segments | Observed; SPI/DIO/QIO functional matrix separately passed 252 transfers. |
| Application startup and first FreeRTOS software IRQ7 | Observed. |
| RTC counter and timed wake comparator | Component tests passed, including virtual-time boundaries, wrap and reset retention. |
| Complete RTC/PHY clock initialization | **Current first fault:** write zero to `0x60000740`, PC `0x4022814b`, `sleep_opt_bb_on_8266`. Other power/analog fields remain unqualified. |
| Writable NOR and coherent data/instruction cache | Component foundation passed: dedicated/USER program and erase, persistence and actual TCG execution after guest cache flush. Explicit opt-in; readonly default retained. |
| Required NVS initialization and backup-MAC storage | Writable foundation is present; the actual SDK NVS path remains unvisited behind the RTC fault. |
| Hardware watchdog initialization | Source-discovered remaining dependency; its actual registers are still unmapped. |
| First `Hello world!` | Not observed. |
| Chip/flash information and countdown 10..0 using `vTaskDelay` | Not observed; scheduling and delay timing still need actual guest verification. |
| Guest `esp_restart()` and a second greeting | Not observed; the real SDK RF/clock/reset path still needs qualification. |

This is a sequence of gates, not a percentage. Device work behind different
gates varies greatly. Twenty-eight passing C tests are regression evidence,
not a claim that twenty-eight units of the complete SDK task are finished.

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
component foundation is now qualified; its real SDK use remains to be checked:

1. Finish the RTC/analog clock and power-configuration contract around the
   current fault. The counter, absolute alarm and timed event are now present;
   they do not establish the still-unknown power-domain fields.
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
3. Implement the watchdog used by the enabled `esp_task_wdt_init()`, plus
   verify remaining GPIO/reset-reason/pthread startup interfaces. The linked
   function accesses `0x60000900/904/908/914`, configures the existing DPORT
   watchdog gate and installs CPU IRQ8. A latch alone does not supply watchdog
   timeout, feeding, IRQ and reset behavior.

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
python -B tools/report_esp8266_sdk_progress.py --case .build/esp8266-rom-trace18 --out .build/esp8266-rom-trace18/progress-next.json
```

Actual historical checks identify the changing first fault correctly:
Trace13 `0x3ff00000`, Trace15 `0x60000724`, Trace17/18 `0x60000740`. Each newly
collected stock trace should update this checklist and save another report.

[Source/config/function-address audit](validation/esp8266-hello-path-review-20261227.json),
[current trace](validation/esp8266-rom-trace18-20261227.json),
[writable-flash results](validation/esp8266-flash-write-smoke02-20261227.json),
[RTC regression results](validation/esp8266-rtc-timer-smoke01-20261227.json)
and [full forward plan](ESP8266_PLAN.md) retain the exact evidence and limits.
The complete yoRadio objective, existing-model compatibility/integration
regressions and installed/consumer-runtime protection remain unchanged.
