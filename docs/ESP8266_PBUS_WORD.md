# ESP8266 PBUS software word at 0x600005a0

This is an explicitly approximate, chip-private SDK profile. It is disabled
by default; enabling another PHY/SAR/RTC profile does not enable it. The
implementation and reconstructed ROM listing label the approximation in
source comments. Other chip models and installed runtimes are unchanged.

## Evidence and priority

No authoritative ESP8266 field/reset/timing specification for this word was
established in this review. ESP8266 documentation remains the first authority;
the next evidence is the actual ESP8266 SDK/ROM instructions, followed by
contextual board observations. [ESP32/S3 comparisons](ROM_COMPARISON.md) are
structural cross-references, not substitutes for that chip-specific evidence.

* The retained official RTOS SDK `89a3f254` performs
  `(previous & 0xe0ffffff) | 0x1c000000` in `chip_v6_rf_init`.
  In the retained diagnostic ELF, the read is `0x402581c2` and the write is
  `0x402581d3`. The literals and the intervening AND/OR instructions are checked.
* ROM `rom_pbus_force_test`, `0x4000747c`, writes a command at `0x60000594`,
  reads `0x600005a0`, waits while bit31 is set, then clears command bit1.
  The [annotated listing](rom/esp8266-rom.annotated.txt) explains the exact
  accesses. `rom_pbus_rd` uses a separate packed-data region at `0x600005a4`.
* Two local board samples after station start/wait agree with the SDK field
  and a clear bit31. They do not establish power-on values, intermediate
  transitions, timing or effects of changing a bit. Raw values stay private.

## Implemented contract

`esp8266.phy-config` exposes these startup-only properties:

| Property | Default | Meaning |
| --- | --- | --- |
| `pbus-word-approx` | `off` | Enable the separate four-byte MMIO word |
| `sdk-pbus-word` | `0` | Explicit synthetic initial word; does not enable the profile |

When enabled, aligned 32-bit reads return the current word. Writes accept
idempotence or exactly the SDK RMW above, preserving all other input bits.
Other writes and unsupported access widths return a transaction error.
QTest observes survival/nonmutation, not `MemTxResult` or CPU fault delivery.
Reset restores the configured input by model policy, not a claimed silicon
reset value. The new region is appended to the existing PHY device without
changing earlier MMIO indices.

**Our approximation:** software readback only. In particular, a supplied
bit31 remains set through the SDK RMW; no completion timer clears it. The
command/data regions, operation scheduling, readiness, calibration, RF,
interrupts and clock/reset effects remain unimplemented. The model does not
hook or replace SDK/ROM functions.

Example additional opt-in arguments for an isolated diagnostic:

```text
-global driver=esp8266.phy-config,property=pbus-word-approx,value=on
-global driver=esp8266.phy-config,property=sdk-pbus-word,value=0
```

Zero is a declared synthetic input, not a captured board word or a tuned
calibration result. The station controller records the selected profile/input
and keeps physical PBUS, association, DHCP and packet qualification false.

## Validation boundary

The focused component tests cover four declared synthetic seeds (including
bit31 set), independent enable combinations, exact/idempotent RMW, rejected
field changes and byte/halfword/unaligned accesses, startup-only properties,
reset restoration and no implicit virtual-time or CPU-reset progress.
The runtime sequence separately checks compatibility, the complete Hello
restart cycle at ±2%, and default versus enabled station diagnostics.
The [collected outcomes](validation/esp8266-pbus-word.json) are 68 unskipped C
tests and eighteen positive compatibility controllers. The complete unchanged
Hello World cycle passes eleven delays at 999,600.170..1,000,228.245 us
(maximum absolute virtual-delay error 0.039983%), with two ordered ROM entries
and two greetings. Seven companion products, including RISC-V, are explicitly
retained rather than rebuilt. Collection was performed by the task owner;
no independent reviewer result is claimed for this stage.

The official station retains a read fault at `0x600005a0`/PC `0x40257cf2`
with the profile off. With profile on and declared input `0`, its next fault
is a 32-bit read at `0x60000598`/PC `0x40257d0e`. Both diagnostics collect with
QMP/EOF and zero controller errors; initialization, association, DHCP and
packets remain false. Only the private image's NVS sector `0x9000` changes.

A first enabled-profile observer failed before guest launch because of an
argument-list variable typo. That negative remains intact; the fresh corrected
observer changes only those two names, with 24 pure tests passing in ordinary
and optimized Python. Earlier positive runtime families were not replayed or
relabeled against the corrected helper. A test-only compile also refined the
new startup-property oracle to use actual JSON booleans before component runs.
Neither preparation correction changed the compiled model.

The later [independent SDK field profile](ESP8266_RF_INIT_FIELD.md) implements
the next RMW at `0x60000598` and advances its explicit-input station case to
`0x3ff20c70`. It does not change this PBUS word, completion/reset assumptions,
default-off policy or the earlier collected results above.
