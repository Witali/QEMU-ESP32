# ESP8266 SDK application restart

## Qualified current result

Source `bd6b73e239` passes the complete unchanged official SDK cycle: first
greeting, all eleven one-second delays, application-requested execution of the
ROM reset entry and a second greeting. The [sanitized collected result](validation/esp8266-sdk-restart-20261229.json)
records 999,600,170..1,000,228,245 virtual ns per delay, within +/-2% with a
maximum absolute error of 0.039983%. No ROM/SDK patch or host reset was used.

The same final product passes 58 focused LX106/LX6/LX7 cases (61 passes with
reset replays), including six GDB checks, and fourteen compatibility
controllers for ESP8266/ESP32/C3/S3. These include 57 ESP8266 C tests,
252 SPI transfers and seventeen controller cases. All final guests and owners
collected cleanly; installed and consumer-pinned runtimes remain unchanged.

This acceptance requires the explicit approximation options described below,
`-icount shift=3,sleep=off` and accepted UART LF virtual timestamps. It does
not qualify physical oscillator/PLL/instruction-cycle timing, Wi-Fi or yoRadio.
The original negatives remain historical evidence, including the reset test
that incorrectly expected sticky `DEBUGCAUSE` to clear.

## Source-bound sequence

The unchanged official SDK04 Hello World calls `esp_restart()` after its
countdown. The bound ELF contains `clockgate_watchdog` at `0x401049e0`,
`esp_restart` at `0x402189e0` and `__esp_soc_restart` at `0x40100f28`.
This sequence is distinct from a QMP reset or a watchdog timeout.

## Documentation and other implementations

Public text sources rechecked on 29 December 2026:

| Reference | What it establishes | Limit for this model |
| --- | --- | --- |
| [Espressif TRM v1.7](https://documentation.espressif.com/esp8266-technical_reference_en.pdf) | Published GPIO/SPI/UART/timer interfaces | No DPORT chapter or complete `0x3ff00018` field description was found in this document |
| [Official SDK system API](https://docs.espressif.com/projects/esp8266-rtos-sdk/en/latest/api-reference/system/system.html#_CPPv211esp_restartv) | `esp_restart` restarts the CPU, does not return and is distinguished by `ESP_RST_SW` | Describes the API result, not the undocumented register/domain sequence |
| [Bound SDK eagle_soc.h](https://github.com/espressif/ESP8266_RTOS_SDK/blob/89a3f254b63819035f65d9c5dcdae8864f1a6a8a/components/esp8266/include/esp8266/eagle_soc.h) | DPORT base, `HOST_INF_SEL` at `+0x28`, UART0 pin-swap bit 2 and IRQ gates | No full `+0x18` clock/reset bit map; do not copy this SDK-restricted source into QEMU |
| [esp-open-rtos DPORT header](https://github.com/SuperHouse/esp-open-rtos/blob/master/core/include/esp/dport_regs.h) | Names offset `0x18`, disable bit 3 and a bit-8 pulse in SDK restart | Its own comments explicitly leave bit 8 and its possible SAR relationship unresolved; it does not decode all of `0x7700` |
| [Arduino undocumented header](https://github.com/esp8266/Arduino/blob/master/cores/esp8266/esp8266_undocumented.h) | Names `PERIPHS_DPORT_18` and separate cache/IRAM bank bits | The address name alone does not establish watchdog phase or reset domains |
| [OSLL historical QEMU board](https://github.com/OSLL/qemu-xtensa/blob/xtensa-esp8266/hw/xtensa/esp8266.c) and [related gschorcht board](https://github.com/gschorcht/qemu-xtensa/blob/xtensa-esp8266/hw/xtensa/esp8266.c) | DPORT reads/writes use register storage; a special handler serves SPI/cache control | Offset `0x18` follows generic storage, with no modeled watchdog clock gate/reset-domain effects. These related implementations are useful examples, not independent hardware confirmation |

The older exact repository snapshots and license/API migration review remain
in [the original implementation review](ESP8266.md#existing-implementations).
No external emulator code or bundled firmware was imported for this change.
The old QEMU board files carry their own BSD-style notices; SDK, ROM and other
files retain separate licensing boundaries.

[Mongoose OS's watchdog investigation](https://mongoose-os.com/blog/esp8266-watchdog-timer/)
is another useful physical/reverse-engineering reference for stages, feed and
counter registers. Its binary counter/reload interpretation and 80 MHz claim
do not numerically equal the SDK's nominal `2^n * 0.8 ms` periods: for reload
11 they imply 1.6777216 s versus 1.6384 s, a 2.4% difference. This discrepancy
requires a separate physical watchdog measurement. It is not evidence that
the FreeRTOS application-delay clock needs rescaling, and it does not establish
feed/gate phase behavior. This restart change preserves the existing nominal
watchdog policy rather than silently recalibrating another timer.

| Address | Actual SDK operation | Implemented model contract |
| --- | --- | --- |
| `0x3ff00018` | `clockgate_watchdog(0)` sets bit 3; the nonzero path clears it | Bit 3 gates the private watchdog independently of its enable and IRQ mask |
| `0x3ff00018` | `esp_restart` writes `0xffff00ff`; `__esp_soc_restart` sets then clears `0x7700` | Opt-in opaque readback latch; the other bit/domain meanings remain unresolved |
| `0x3ff00028` | Clears bit 2 before restart; the SDK identifies UART0 pad swapping | Bit-2 storage only; electrical pad routing is outside the character transport |
| `0x60000710` | Writes `0xfe000000` | Additional opt-in RTC profile latch; no CPU reset or invented PLL-ready event |
| `0x60000d40` | `bbpll_cal(1)` writes profile 8, waits 1000 us, then writes profile 4 | Opt-in profile readback only; no measured PLL switching or calibration result |
| `0x60000d48` | Reads, sets bit 1, then clears bit 1 | Readback latch only when both existing ROM-zero-clear and clock approximation options are selected |
| `0x3ff00024` | Disables cache/IRAM-bank selections before the ROM jump | Existing private cache controller contract |

After the register sequence and cache-disable call, the actual SDK executes
`callx0` to `0x40000080` in the retained ROM. The DPORT `0x7700` pulse must
not be replaced by a synthetic whole-machine reset, which would skip this
guest code and conceal missing register behavior.

## Physical UART reference collected

Two ordered passes of seventeen register reads completed on the user-bound
ESP8266 in the ROM download loader. The common ROM family checks passed; the
source-pinned owner collected naturally with no timeout or forced cleanup.
The serial handle closed and a normal-boot reset was requested. No Flash,
register-write command, RAM stub or RF operation was performed. This did not
observe the subsequent firmware boot.

The reviewed non-identifying subset was stable in both passes:

| Register | Loader observation | Interpretation limit |
| --- | --- | --- |
| DPORT `0x3ff00018` | `0xffff00ff` | Matches the bound SDK's restart profile; individual reset-domain effects were not exercised |
| SAR `0x60000d48` | `0x4` | Shows that the loader read profile differs from our zero bootstrap; bit-2 writability/status semantics remain unknown |

These loader observations are not transplanted into flash-boot defaults.
In particular, the loader may gate its watchdog while awaiting UART commands;
that does not establish the gate state during SDK Flash startup. The current
zero bootstrap remains explicitly approximate until that condition is measured.
Raw captures stay local; this summary contains no device identity or private
Flash data.

## Explicit approximation boundary

Functional restart is qualified; the register approximations remain explicit.
Accesses and constants above come from the bound SDK/ROM, but complete hardware
side effects do not follow from those accesses alone. See the
[physical reference plan](ESP8266_PHYSICAL_REFERENCE.md) for the UART-first
measurement route and later JTAG option.

The zero DPORT bootstrap, non-bit-3 DPORT readback and SAR bit-1 latch are
**OUR APPROXIMATION**. The watchdog gate assumes that the remaining
stage duration and pending interrupt are retained; a feed while gated reloads
stage zero without starting its timer. Counter phase and feed/gate behavior
have not been physically measured. This is not a silicon timing specification.

The existing `rtc-power-approx=on` option additionally selects the opaque
DPORT restart profiles; its default remains off. Without it, only the known
DPORT watchdog gate is writable at `0x3ff00018`. SAR restart readback needs
both `rom-zero-clear=on` and `rtc-power-approx=on`; the former alone retains
its previous zero-write-only contract. All state, wiring and semantics stay
private to ESP8266. No ESP32/C3/S3 register contract is inferred from names.

## Required validation

1. Test gate/pending-IRQ independence, preserved remaining stage time, repeated
   writes, gated feed, disable and hardware-reset recovery. Test strict/opt-in
   register boundaries and ensure the opaque pulse does not reset the CPU.
2. Build the changed private device/board/test units and link fresh products
   using read-only qualified base inputs. Preserve every first negative.
3. Boot the unchanged SDK image through ROM. Require the greeting, all eleven
   one-second delays within +/-2%, application-requested restart and a second
   greeting, with no panic or injected host reset. A timing-only pass remains
   insufficient. Do not reset a retained hardware counter merely to satisfy
   an observer's assumed epoch.
4. Run meaningful existing-model regressions against the actual new emulator
   and retain all approximation and hardware-comparison limitations.

No installed or consumer-pinned runtime is replaced by this source work.

## Software-restart observation

The SDK controller now has pure tests for a stronger reset witness. It retains
the historical WDEV counter-epoch result separately. Its new witness requires
an actual ROM-entry execution before the first greeting and another between
`Restarting now.` and the second greeting, with a complete UART timestamp join.
An absent/malformed QMP lifecycle capture, any RESET/WATCHDOG/panic event,
invalid MMIO or panic text rejects acceptance. The fresh runtime check against
the changed model passes these gates independently of the delay measurements.

The SDK-only trace uses QEMU's existing `exec,nochain` logging filtered to
`0x40000080`. Disabling direct TB linking makes execution records observable
and prevents unfiltered linking records from exhausting the bounded log. It
does not patch guest instructions, issue a host reset or alter counter clocks.
The generic ROM diagnostic retains its previous defaults. The +/-2% UART
virtual-time delay requirement remains mandatory, independently of reset proof.

## Historical intermediate results

The first changed emulator built successfully. All fourteen functional
controllers passed, including 56 ESP8266 C tests, 252 SPI transfers, seventeen
ESP8266 controller cases and the existing ESP32/C3/S3 checks. The C3 Flash
helper's nineteen required assertions were independently corrected to ordinary
always-on code. Pure protocol controls cover optimization levels 0, 1 and 2;
the functional C3 matrix retained all 476 checks and five invalid-input cases.

The first unchanged SDK restart run passed all eleven +/-2% delay intervals:
999,600,170 through 1,000,228,245 virtual ns. It then panicked at
`bbpll_cal +0x66`, writing profile 4 to `0x60000d40`. There was one greeting,
no warm ROM entry and no accepted application restart. Clean guest/controller
closure does not change this negative result.

The source now admits that additional profile only in the existing experimental
mode and adds a separate boundary/reset test. Its fresh build passed, followed
by all 57 C tests, 252 SPI transfers, seventeen controller cases and the NMI
check. The earlier fourteen-controller existing-chip result remains separately
bound to its original product; the later SAR-only change does not relabel it.
New constant names identify the observed SDK
sequence, such as `SAR_PROFILE_SDK_BBPLL_BEGIN` and
`SAR_PROFILE_SDK_BBPLL_END`; they do not claim verified hardware field names.

The next unchanged SDK run passed all eleven +/-2% delays without panic and
executed the ROM reset entry a second time. It printed the second ROM banner,
loaded all Flash segments and reached `Loaded app from partition`. It still
did not print a second application greeting within the finite observation.
At that intermediate checkpoint full-cycle acceptance remained false. The
final instruction was the first
store of ROM `memset`, called by FreeRTOS `prvInitialiseNewTask` to fill a stack.
Its destination matched a retained store watchpoint while the CPU's current
interrupt level equaled the debug level. The shared Xtensa watchpoint
eligibility contract was then reviewed separately. These observations alone
do not qualify a CPU/debug correction.

### Warm-start watchpoint discriminator

The bound SDK's context-switch assembly installs a store watchpoint at the
task stack base, with `DBREAKC0 = 0x80000038`. At the later warm-start stop,
`DBREAKA0` and the first `memset` destination were both `0x3ffea578`.
`PS.INTLEVEL` was 2, matching LX106's configured debug level 2, while
`DEBUGCAUSE` remained zero. The SDK caller fills a new task stack with `0xa5`;
this is ordinary application initialization rather than an MMIO transaction.

The existing Xtensa debug exception helper suppresses a debug exception when
the current interrupt level is at least the debug level. Its instruction
breakpoint eligibility uses the same condition. Before this correction, the
data-watchpoint path entered the before-access stop and then exited the CPU loop
even when that exception was suppressed. QEMU's generic watchpoint API provides
`debug_check_watchpoint` precisely to decide whether a matching architectural
watchpoint should fire before that stop; Xtensa previously did not implement it.

The focused qualification distinguishes masked accesses that must retire from
unmasked accesses that must still trigger the guest debug handler. It covers
LX106, LX6 and LX7, followed by fresh existing-model regressions and the SDK
cycle. No retained watchpoint was cleared as a workaround, no SDK code patched,
and no DPORT reset domain invented to obtain the greeting.
The old emulator subsequently reproduced the exact equal-mask, before-access
store stall on all three cores in vendor-free fixtures. Each had two stable
PC/PS/DBREAK/DEBUGCAUSE snapshots and clean guest/controller closure. This
confirms a pre-existing shared defect rather than an ESP8266-only regression.

The correction adds the pure eligibility predicate at the existing BP_CPU-only
TCG hook. It preserves DBREAK state, watchpoint objects, access masks and the
eligible exception path. Its one-file compile and system link passed, with
the private ESP8266 objects retained unchanged. The 58-case matrix, fresh
fourteen-controller compatibility and complete SDK cycle all subsequently
passed against that actual product. A first reset-test negative was retained:
CPU reset preserves `DEBUGCAUSE`, so the corrected observer samples it while
stopped before each pass. Only the earlier masked/nonmatching phase compares
against that measured baseline; exact final cause/slot/EPC/EPS/pre-access memory
and progress checks remain mandatory. CPU reset semantics were not changed.
