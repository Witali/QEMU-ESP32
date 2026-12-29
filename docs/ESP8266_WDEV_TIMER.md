# ESP8266 WDEV TSF0 timer candidate

## Counter scale and future calibration

The nominal SDK-visible scale is one microsecond per count (equivalent to
1 MHz). The [official SDK header](https://github.com/espressif/ESP8266_RTOS_SDK/blob/89a3f254b63819035f65d9c5dcdae8864f1a6a8a/components/esp8266/include/esp8266/eagle_soc.h#L132-L145)
identifies WDEV_COUNT_REG at 0x3ff20c00 separately from the TSF0 time/target
registers. The [Espressif Non-OS reference, section 3.2.4, mirrored PDF](https://www.fdi.ucm.es/profesor/mendias/TFE/recursos/NodeMCU/2c-esp8266_non_os_sdk_api_reference_en.pdf#page=25)
uses that count register in its timer example; the
[RTOS watchdog implementation](https://github.com/espressif/ESP8266_RTOS_SDK/blob/89a3f254b63819035f65d9c5dcdae8864f1a6a8a/components/esp8266/source/task_wdt.c#L65-L78)
writes its microsecond argument directly to the TSF0 target.

This supports the nominal unit, not a measured physical clock-tree or
sleep-coupling contract. The model currently advances WDEV by one tick per
1,000 QEMU virtual nanoseconds. Calibration must independently check counter
rate, comparator expiry, IRQ delivery/handling and FreeRTOS wake-up. The SDK
historical +/-10% delay reassessment changed none of those mechanisms. The
current accepted-LF virtual-time policy is +/-2%; the original +/-3% witness
remains a calibration reference. See the [current checklist](ESP8266_HELLO_WORLD_STATUS.md).

## Retained implementation qualification

Qualified on 28 December 2026 at source `a5da0fa6473ed1dfc81a38a76497cdf9ba39ee27`.
[Build01](validation/esp8266-wdev-build01-20261228.json),
[50 C tests/252 SPI/seventeen cases](validation/esp8266-wdev-smoke01-20261228.json)
and the [actual NMI/RFI3 guest](validation/esp8266-wdev-nmi01-20261228.json)
passed. The later private UART FIFO correction `bdc47132ca` passed 51 C tests
and brought the unchanged SDK to its first greeting and full countdown text.
That historical checkpoint still failed delay/restart. The later
[current qualification](ESP8266_HELLO_WORLD_STATUS.md) passes the complete SDK
cycle at +/-2%. This remains an explicit software model, not RF/silicon validation.

## Source-bound contract

Official SDK `89a3f254b63819035f65d9c5dcdae8864f1a6a8a` supplies the register
addresses and bit definitions in `esp8266/eagle_soc.h`. Its `task_wdt.c`
calls `wDev_MacTimSetFunc(nmi_check_wd)` during normal task-watchdog startup.
The frozen configuration enables `CONFIG_ESP8266_NMI_WDT`. PWM uses
`US_TO_MAC_TICK(t) (t)` and its source comments describe microsecond timing.
The linked `nmi_set_wd_time` follows the same register-write sequence.

The reviewed ELF function at `0x40102b4c` loads literal `0x40102b44` =
`0x3ff21014`, ORs bit 31 using literal `0x40100098` = `0x80000000`, then stores
the callback in DRAM. The exact FIQ entry at `0x40102c38` loads these addresses:

| Address | Reviewed software use / candidate subset |
| --- | --- |
| `0x3ff20c00` | Independent microsecond count used by SDK clock accounting; readonly low32. |
| `0x3ff20c18` | Existing DPORT event mask; remains owned by that device. |
| `0x3ff20c20` | FIQ raw event word; candidate produces only TSF0 bit27. |
| `0x3ff20c24` | FIQ writes `0x08000000` to acknowledge TSF0; modeled W1C. |
| `0x3ff20c84` | FIQ reads TX status before testing bit27. Readonly 0 because this candidate has no transmit engine. |
| `0x3ff21004/08` | TSF0 low/high counter words. |
| `0x3ff21014` | TSF-update enable bit 31, used by `wDev_MacTimSetFunc` and PWM. |
| `0x3ff21018/1c` | Software timestamp low/high; SDK writes low0, high0, low0. |
| `0x3ff21098` | Timer enable bit 31. |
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
  CPU frequency. The free count runs continuously; TSF runs only with bit 31.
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

## Collected finite qualification

Four new C cases cover clock/pause/software timestamp/reset; exact comparator
boundaries, DPORT masks, pending/W1C/no replay; target reprogramming/cancellation/
pause/past equality; low-word rollover and malformed accesses. All previous 46
assertions remain unchanged. The collected WDEV total is 50; the later UART
case raises it to 51 without changing the timer implementation.

The historical [prepared Build01](validation/esp8266-wdev-build01-prepared-20261228.json)
and [prepared NMI fixture](validation/esp8266-wdev-nmi-prepare01-20261228.json)
correctly record never-launched status at their preparation time. After actual
physical-window closure, fresh launch checks reverified 44 local/20,790 external
pins and resources. The five sequential compiler/link commands passed with
one compiler and zero warnings; every Job closed naturally with unchanged pins.

The original synthetic guest executes WAITI15, receives TSF0 NMI with masked
ordinary interrupts, reads pending27, acknowledges it, records EPC3/EPS3 and
executes RFI3. Correct return EPC 0x40100154, saved/restored PS 0x2f, handlerPS 0x33,
raw bit 27 followed by 0, INTENABLE 0 and an elapsed TSF counter were observed.
This proves actual core/vector delivery and return for that fixture, separately
from the unchanged SDK's FIQ implementation and normal watchdog lifecycle.

[Trace30](validation/esp8266-rom-trace30-20261228.json) passes the previous WDEV
fault and reaches byte UART FIFO output at `uart_tx_char` 0x402170f4. That
separate correction preserves word FIFO accesses while accepting exactly FIFO
byte reads/writes; halfwords and byte accesses to other UART registers remain
rejected. Both UARTs, RX consumption, loopback and actual backend bytes pass
the added C case. Later stock SDK greeting and the still-negative delay/restart
test are linked in the current plan; whole-SDK, Wi-Fi, silicon and other-chip
integration acceptance are not inferred.
