# ESP8266 SDK field word at 0x60000598

This is an independent, default-off software profile in the private ESP8266
PHY device. **Our approximation:** configured-input readback plus the exact
SDK RMW, without asserted hardware RF, clock, IRQ, calibration or reset effects.
Those limits are also comments beside the implementation.

## Source-bound evidence

The official ESP8266 RTOS SDK `89a3f254` executes the following in
`chip_v6_rf_init`, immediately after the previously qualified `0x600005a0`
sequence. In the retained diagnostic ELF, the addresses are:

| Instruction / literal | Verified operation |
| --- | --- |
| `0x402581d5`, literal `0x4025810c` | Load register address `0x60000598` |
| `0x402581d8`, literal `0x40258110` | Load mask `0xcfffffff` |
| `0x402581de` | Read the old 32-bit word |
| `0x402581e0` | AND the old word with the mask |
| `0x402581e3`, literal `0x40256a30` | Load `0x10000000` |
| `0x402581e6` | OR that value into the masked word |
| `0x402581ef` | Write the new word to the same address |

Reconstructed access subset, not original source or a silicon specification:

```c
/* SDK sequence only: field bits29:28 become binary 01.
 * Bits31:30 and bits27:0 are preserved. Their meanings remain unknown. */
word = read32(0x60000598);
write32(0x60000598, (word & UINT32_C(0xcfffffff)) | UINT32_C(0x10000000));
```

The retained mask ROM was checked for a direct literal `0x60000598` and the
candidate load/store offsets `0x98/198/298/398/498/598`; none was found. This
bounded static check does not rule out computed pointers or indirect access.
The [annotated ROM](rom/esp8266-rom.annotated.txt) now identifies this SDK
register in its address index without inventing a reviewed ROM access.
Adjacent ROM PBUS command `0x60000594`, status `0x600005a0` and data base
`0x600005a4` do not specify this word's bits or side effects. No ESP32 analogy
overrides ESP8266-specific evidence, and no new physical experiment was used.

## Implemented approximation

| Startup-only property | Default | Contract |
| --- | --- | --- |
| `rf-init-field-approx` | `off` | Enable only the appended four-byte region at `0x60000598` |
| `sdk-rf-init-field-word` | `0` | Explicit synthetic initial input; setting it does not enable the region |

Aligned 32-bit reads return the current word. Writes accept idempotence or
exactly `(previous & 0xcfffffff) | 0x10000000`. Other changes and unsupported
widths return a transaction error. QTest checks resulting readback and
nonmutation; it does not expose `MemTxResult` or qualify CPU error delivery.

Reset restores the configured input as a model policy. Zero is the declared
model default, not a measured power-on value or invented completion result.
Existing profiles, mappings and defaults remain independent. Earlier MMIO
indices, shared chip implementations and installed runtimes are unchanged.
No timer clears a status bit, no RF operation is scheduled, and SDK/ROM code
is neither patched nor intercepted.

Example additional flags for the isolated station diagnostic:

```text
--rf-init-field-approx --sdk-rf-init-field-word 0
```

The runtime controller also retains the previously explicit synthetic
BB/RF/PBUS inputs. Every supplied value and approximation is reported;
successful diagnostic collection is separate from station initialization,
association, DHCP and packet acceptance. Actual validation follows the
product-bound component, compatibility, full Hello ±2% and station cases.

## Collected validation

The [actual results](validation/esp8266-rf-init-field.json) pass 70 unskipped
ESP8266 C tests and all eighteen compatibility controllers, including existing
ESP32/C3/S3 workflows. New controls cover four synthetic seeds, independent
enable combinations, field/high-bit preservation, rejected writes/access
widths, startup-only properties, reset restoration and sibling PBUS readback.
Two native products are newly compiled; seven unchanged companion products,
including RISC-V, are explicitly retained rather than rebuilt.

The complete unchanged SDK Hello World cycle passes all eleven accepted-UART-LF
virtual delays at 999,600.170..1,000,228.245 us, maximum absolute error 0.039983%.
Two ordered ROM entries and two greetings establish the application-requested
restart without host reset. This qualifies the deterministic virtual-time
cycle, not physical clock calibration or host-wall performance. Historical
counter-poll timing limits remain separate.

With the previous explicit profiles and the new profile **off**, station
still faults on a 32-bit read at `0x60000598`, PC `0x40257d0e`. With the new
profile **on** and declared initial word `0`, it advances past the read/RMW/write
to a 32-bit read at `0x3ff20c70`, PC `0x40257d24`. Both diagnostics close with
QMP/EOF, zero controller errors and no remaining owned processes. Only sector
`0x9000` of each private SDK Flash copy changes. Wi-Fi initialization,
association, DHCP and packet acceptance remain false.

All four runtime families and the compiler close naturally with unchanged
inputs. The observer's 27 pure controls pass in ordinary and optimized Python.
Collection is by the task owner; no independent-review result is claimed.
No physical register experiment, firmware write or installed-runtime promotion
occurred. The next `0x3ff20c70` contract remains an explicit future step.
