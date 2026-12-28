# ESP8266 WDEV TSF0 timer candidate

Source-only preparation on 28 December 2026. The qualified executable remains
source `5a1cb285d2`, with 46 C tests / 252 SPI reads / seventeen controller
cases. Its [Trace29](validation/esp8266-rom-trace29-20261228.json) first reads
`0x3ff21014` at PC `0x40102b55`, `wDev_MacTimSetFunc` +0x9. Zero greetings
are observed. This new candidate and its four additional C tests have **not
been compiled or executed**. New compiler/VM starts remain held for root's
physical Bluetooth keyboard test until that owner reports closure.

## Source-bound contract

Official SDK `89a3f254b63819035f65d9c5dcdae8864f1a6a8a` supplies the register
addresses and bit definitions in `esp8266/eagle_soc.h`. Its `task_wdt.c`
calls `wDev_MacTimSetFunc(nmi_check_wd)` during normal task-watchdog startup.
The frozen configuration enables `CONFIG_ESP8266_NMI_WDT`. PWM uses
`US_TO_MAC_TICK(t) (t)` and its source comments describe microsecond timing.
The linked `nmi_set_wd_time` follows the same register-write sequence.

The reviewed ELF function at `0x40102b4c` loads literal `0x40102b44` =
`0x3ff21014`, ORs bit31 using literal `0x40100098` = `0x80000000`, then stores
the callback in DRAM. The exact FIQ entry at `0x40102c38` loads these addresses:

| Address | Reviewed software use / candidate subset |
| --- | --- |
| `0x3ff20c00` | Independent microsecond count used by SDK clock accounting; readonly low32. |
| `0x3ff20c18` | Existing DPORT event mask; remains owned by that device. |
| `0x3ff20c20` | FIQ raw event word; candidate produces only TSF0 bit27. |
| `0x3ff20c24` | FIQ writes `0x08000000` to acknowledge TSF0; modeled W1C. |
| `0x3ff20c84` | FIQ reads TX status before testing bit27. Readonly 0 because this candidate has no transmit engine. |
| `0x3ff21004/08` | TSF0 low/high counter words. |
| `0x3ff21014` | TSF-update enable bit31, used by `wDev_MacTimSetFunc` and PWM. |
| `0x3ff21018/1c` | Software timestamp low/high; SDK writes low0, high0, low0. |
| `0x3ff21098` | Timer enable bit31. |
| `0x3ff2109c/a0` | Timer target low/high. |

The FIQ prefix saves the current mask, reads raw events and TX status, masks
events, tests bit27 and calls the stored callback. Its normal timer branch
writes bit27 to `0x3ff20c24`, removes that cause from its local event word,
then reaches the epilogue. The epilogue closes the NMI gate before restoring
the saved event mask; the assembly NMI vector later reopens the gate. These
instructions establish the bit27 path; other FIQ branches are not modeled.

An [official SDK issue](https://github.com/espressif/ESP8266_RTOS_SDK/issues/1001)
also reports the PWM dependency on the DPORT NMI gate and TSF0 event mask.
[Historical community analysis](https://raw.githubusercontent.com/pfalcon/esp8266-re-wiki-mirror/master/WDev_ProcessFiq_%28IoT_RTOS_SDK_0.9.9%29.mw)
corroborates TSF0 bit27 for an older SDK, but is not the register oracle for
this implementation. A newly found independent
[BekenEmulator](https://github.com/openshwprojects/BekenEmulator) README claims
ESP8266 MAC timers and the repository declares GPL3. Its timer implementation
files were not available through the attempted web reads; their behavior,
current revision and test coverage are not verified here. No implementation
code, CPU interpreter, crypto code or firmware was imported.

## Model policies and limits

The implementation is private `hw/timer/esp8266_wdev.c`, conditionally built
only for the existing `CONFIG_XTENSA_ESP8266`. The ESP8266 board constructs it
and connects its event output to existing DPORT input 27. No ESP32/C3/S3 timer,
shared Xtensa code, DPORT semantics, CPU clock or installed runtime is changed.
The existing 46 test cases are retained without changing their assertions.

- Counters use `QEMU_CLOCK_VIRTUAL` at one tick per 1000 ns, independent of
  CPU frequency. The free count runs continuously; TSF runs only with bit31.
- **Our assumptions, not verified silicon behavior:** digital reset zeros
  both counters, configuration, target and pending state; software half-writes
  immediately commit the composed 64-bit timestamp; rebasing on a clock transition
  or software timestamp write drops sub-microsecond fractions. Writing the
  same run control again does not rebase the counter.
- A running enabled timer schedules an unsigned 64-bit equality deadline. Past
  targets wait for wrap. Deadlines outside QEMU's signed-nanosecond range are
  left unscheduled; no truncated or forced-ready event is generated. Equality
  in the current tick is dispatched on the next virtual timer turn.
- **Our one-shot/rearm policy:** expiry latches pending bit27 and does not
  clear enable; W1C acknowledges pending without replaying that expiry.
  Disable cancels future expiry without acknowledging an existing event.
  A new target or a fresh enable edge rearms. Pausing TSF freezes the counter
  and deadline; continuing resumes from that counter value.
- Low/high timestamp reads are separate; callers must handle rollover.
  The software timestamp words read back their written latch values.
- Only aligned 32-bit accesses to the listed registers are accepted. Counter/raw
  event/TX-status writes, unknown TSF configuration bits and nearby holes fail.
  W1C masks without bit27 have no effect. TX status reads of 0 solely represent
  the inactive engine; this does not add packet, radio or Wi-Fi compatibility.
- Reset cancels the pending timer and clears the source. Transition-only IRQ
  output matches DPORT's existing edge-preservation convention. RTC state and
  other external event inputs retain their existing reset contracts.

## Finite qualification still required

The four new C tests cover clock/pause/software timestamp/reset; exact alarm
boundaries, both DPORT masks, pending/W1C and no replay; target reprogramming,
cancel/resume/past targets; and low-word rollover with malformed accesses.
The planned C total is 50, not a collected result. Preserve the previous
46-case evidence and all old SDK images/cases.

The [prepared Build01 capsule](validation/esp8266-wdev-build01-prepared-20261228.json)
is frozen at source `a5da0fa6473ed1dfc81a38a76497cdf9ba39ee27`: five sequential
board/WDEV/qtest compile/link commands, one compiler, 300 seconds and no VM.
Its 44 local / 20,790 external pins were unchanged and output directories
were empty at preparation. This is not a build result or launch grant.

The [prepared synthetic NMI fixture](validation/esp8266-wdev-nmi-prepare01-20261228.json)
uses the established test tools and no vendor code. Native LX106 decoding
confirms WAITI15 and RFI3 while an analysis-only ELF wrapper preserves every
loadable byte. Its runtime checker requires vector entry with INTENABLE0,
saved INTLEVEL15, TSF0 pending/W1C, the correct EPC3 return and restored PS.
Generation and decoding passed; **the fixture has not executed and runtime
passed remains false**. Actual SDK FIQ handling remains a separate gate.

After root releases the physical window: freeze an exact source/owner/argv/
input/resource capsule for one compiler at a time, then qualify the candidate
with all retained controller/SPI/TCG cases. Follow with a separate unchanged
SDK04 trace on a fresh private writable flash output copy. Confirm the old
fault is passed and capture the next actual boundary. Actual LX106 NMI entry,
FIQ acknowledgement and RFI return still need guest evidence, followed by the
full greeting, eleven one-second delays, guest restart and second greeting.
Only then advance to the separately owned ESP8266 yoRadio firmware.
