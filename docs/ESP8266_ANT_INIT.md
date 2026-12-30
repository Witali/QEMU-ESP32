# ESP8266 SDK antenna-startup word profile

## Source evidence

The [qualified explicit BB input](validation/esp8266-phy-sample-20261230.json)
reaches a 32-bit read at `0x60009b00`, PC `0x4025a21a`, in
`ant_switch_init +0x76`. Station initialization and networking remain open.

The local unmodified official SDK revision is
`89a3f254b63819035f65d9c5dcdae8864f1a6a8a`; the station ELF SHA-256 is
`c5ffbdbc29dd252a0d0eb467909c4c19ba3ce578dd8e19b6b4391a89f075487a`.
This is the same image used for the qualified sample-input diagnostic.
Its 165-byte `ant_switch_init` starts at `0x4025a1a4`.
Disassembly beginning at its actual conditional-branch targets distinguishes
instructions from padding that confused a linear listing. Its shared tail
at `0x4025a211` performs these operations:

| Address | SDK operation | Established boundary |
| --- | --- | --- |
| `0x60009b00` | Read, OR `0x00800000`, write | Sets bit 23; no CCA-status meaning is inferred. |
| `0x60009b08` | Read, AND `0xffffc3ff`, OR `0x800`, write | Replaces the four-bit field at bits 13:10 with encoding 2. |
| `0x60009a28` | Write `2` | Only this software write shape is established. |

The optional earlier branches write repeated-byte encodings to `0x60009d60`
and `0x60009d64`, depending on SDK configuration bytes. Another branch jumps
past those stores directly to the shared tail. Those optional table registers
are not implemented or characterized by this stage.

The public [ESP8266 TRM](https://documentation.espressif.com/esp8266-technical_reference_en.pdf)
does not provide these field contracts. A community
[memory-map discussion](https://esp8266.ru/forum/threads/dokumentacija-na-esp8266-na-nashem-sajte-popolnjaemyj-razdel.5/)
mentions bit 28 at `0x60009b00` in connection with CCA; that is a different bit
from this SDK operation and is not adopted as a hardware specification.
No third-party implementation code, radio firmware or physical measurements
are imported.

## Our explicit approximation

The model adds startup property `ant-init-approx` to the existing
private `esp8266.phy-config` device. It defaults to false, independently of
the existing BB sample and RTC/SAR startup options. The three new four-byte
regions are disabled unless this property is selected; gaps stay unmapped.

**OUR APPROXIMATION:** each enabled region is a readback latch whose model
reset value is zero. It accepts only its listed SDK write word. Repeated writes
of that word are idempotent. Other values, including zero writes and bit 28,
and partial/unaligned accesses are rejected without mutation. The configured
option persists through reset while all three latch values clear to zero.

These deterministic reset/readback rules are model policy, not verified
silicon defaults. The property is startup-only. There is no antenna switching,
RF measurement, channel-ready/CCA indication, interrupt, clock change,
calibration completion or coupling to the external sample input. Existing
`0x60009d74` configuration and sample-reset policies remain unchanged.

The station tool exposes an explicit `--ant-init-approx` option and records
its selection separately from `--sdk-bb-sample`. Neither option qualifies
physical behavior or association/DHCP/packet exchange. No guest code or vendor
function is replaced or skipped.

## Current qualification status

The [fresh qualification](validation/esp8266-ant-init-20261230.json) passes
three private C translation units/two ordered links, all 63 C tests and sixteen
compatibility controllers. The tests cover all sixteen option combinations,
the exact SDK operations, rejected writes/widths/gaps, startup-only selection,
reset and sample/config/clock isolation. ESP32/C3/S3 checks remain positive.
Fifteen station-observer plus eighteen retained SDK-observer methods pass in
ordinary and optimized Python; C checkpatch reports zero errors and warnings.

A new complete Hello World cycle passes eleven +/-2% virtual delays, real
warm ROM entry and a second greeting. Maximum absolute virtual-delay error is
0.039983%; this does not qualify host pacing or physical oscillator accuracy.

Three station diagnostics close cleanly through QMP and EOF:

| Explicit input/profile | Actual first unsupported read | Actual panic PC |
| --- | --- | --- |
| No sample, antenna profile off | `0x60009800` | `0x40104c03` |
| Sample `0`, antenna profile off | `0x60009b00` | `0x4025a21a` |
| Sample `0`, antenna profile on | `0x600005e8` | `0x40257c8b` |

The enabled case progresses past `ant_switch_init` into
`chip_v6_rf_init +0x43`. Its next 32-bit read contract is not yet established.
All three cases alter only sector `0x9000` of a private flash copy. None reaches
station initialization completion, connection or IP acquisition. No sample
value was tuned, SDK code replaced, physical radio used or success flag added.
All owners collect naturally with unchanged inputs and no remaining processes.

The full objective remains the official SDK and actual yoRadio networking,
peripherals and audio path in the existing QEMU model, not a successful log
line or a substituted application.
