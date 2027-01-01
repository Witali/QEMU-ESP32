# ESP8266 PBUS mode control at 0x60000594

This is a source-bound, collected software-mode subset. It does not
implement PBUS transactions, analog registers or Wi-Fi connectivity. The
preceding [MAC/PHY milestone](ESP8266_MAC_PHY_CONTROL.md) remains attached to
its original products.

## Evidence and separate paths

Official ESP8266 documentation takes precedence over software reconstructions.
The [ESP8266 TRM](https://documentation.espressif.com/esp8266-technical_reference_en.pdf)
does not supply a PBUS field contract in the inspected material. The following
accesses are established from the retained official SDK and mask ROM, not
inferred from ESP32 registers or peripheral names.

The ordinary station ELF uses SDK `89a3f254`. Its actual first unsupported
read at PC `0x40256d61` is in `ram_pbus_debugmode`, not the similarly named
mask-ROM function. The retained diagnostic ELF has a different link layout.

| Actual SDK instruction / constant | Established software operation | Limit |
| --- | --- | --- |
| Literal `0x4025608c = 0x60000594`; load `0x40256d61`; branch `0x40256d6d` | Test PBUS control bit0 before the conditional MAC/PHY wait | Does not establish a hardware reset value or radio readiness |
| Literal `0x4025626c = 0x60009b08`, mask `0x40256d54 = 0x08000000`; RMW `0x40256d79..81` | Set companion bit27, preserving other bits | The community sleep label is not a power/clock specification |
| RMW `0x40256d8b..93` | Set PBUS control bit0, preserving other bits | No automatic effect on status/data or the companion word is established |
| `rom_pbus_workmode`, `0x4025627d..89` | Clear control bit0 with mask `-2` | A guest RMW, not a hardware self-clear |
| Literal `0x40256270 = 0xf7ffffff`; RMW `0x40256294..9c` | Clear companion bit27, preserving other bits | No automatic wake or RF completion follows |
| SDK `rom_pbus_force_test`, `0x40256094..e3` | Pack a separate command using bit1 and caller arguments, poll status bit31, then clear command bit1 | A distinct transfer path; not implemented by accepting mode-bit writes |
| SDK `rom_pbus_rd`, `0x402560f0..616b`; mask-ROM `rom_pbus_rd` | Read a packed data window beginning at `0x600005a4`, extract nine bits using a selector table | Returned data and the analog transaction engine remain unsupported |

The selected literal words and sixteen SDK instruction encodings were joined
to the actual retained ELF bytes. Fifteen additional ROM instruction encodings
and their literals/masks were checked against the retained 64 KiB image;
the listing's instruction/data rows remain unchanged.
Mask-ROM `rom_pbus_debugmode` independently
loads the command at `0x40007392`, sets bit0 at `0x400073fa..7400` and also
accesses the companion at `0x400073e3..ec`. Mask-ROM force-test at
`0x4000747c` polls the separate `0x600005a0` bit31; that is not evidence that
changing mode completes a transfer or produces valid data.

Pinned [teatime-os RF code](https://github.com/23watejona/teatime-os/blob/0cd0483f53f2210a2745c47980c0a5461e175d97/src/device/wifi/wifi_rf.c)
corroborates the set/clear pair and separates force/data operations. Its
[PBUS initialization](https://github.com/23watejona/teatime-os/blob/0cd0483f53f2210a2745c47980c0a5461e175d97/src/device/wifi/wifi_pbus.c)
also modifies upper control fields and timing words; those additional shapes
are not qualified by this subset. MIT was checked for that project; no
external implementation code is copied into the device.

## Explicit approximation and tests

The new ESP8266-private `pbus-control-approx` property is default-off.
`sdk-pbus-control` declares a synthetic 32-bit initial word and does not enable
the region. **Our approximation:** aligned 32-bit readback, idempotence and
bit0 set/clear only. All other writes and unsupported widths return an error.
Reset restores the configured word by model policy; zero is not a measured
silicon reset value.

Only when both `pbus-control-approx` and the existing `ant-init-approx` are
enabled, the existing word at `0x60009b08` additionally accepts bit27 set/clear
RMWs preserving all other fields. Its earlier antenna-initialization write
and reset-zero policy remain. Neither word updates the other automatically.
The other two antenna words gain no new write shapes.

This leaves status bit31 and the independently configured status input
unchanged. No ready bit, packed data, calibration, IRQ, timer, CPU clock,
power or reset effect is synthesized. Old profiles, mappings and other chips
retain their behavior. Required operations and checks are always-on.

New C controls cover four synthetic seeds, disabled/enabled modes, field
preservation, rejected force/payload/unrelated writes, widths/alignment,
startup-property immutability, independent companion options, reset and
absence of fabricated status/IRQ/time/reset effects. QTest can observe
survival and nonmutation; its OK reply does not expose `MemTxResult`.

## Collected qualification

The [actual collected results](validation/esp8266-pbus-control.json) bind two
new products to the compiled source. All eighteen compatibility controllers,
75 ESP8266 C cases without skips, and thirty-three ordinary plus thirty-three
optimized Python observer controls pass. Seven other products are explicitly
retained; the RISC-V executable was not rebuilt. Source, recipes and envelope
passed independent review; the published summary records the task-owner
actual-output collection.

The complete unchanged Hello World repeats eleven virtual delays within
+/-2%, normal application restart, two ordered ROM entries and two greetings.
Maximum absolute virtual-delay error is 0.039983%; host-paced and physical
clock accuracy remain separate. All finite owners close naturally with
unchanged inputs and envelope. No board or installed runtime changed.

With all earlier declared profiles retained and the new option disabled,
station still faults on read32 `0x60000594`, PC `0x40256d61`. With the new mode
and fixed synthetic input `0`, the actual first panic is PC `0x402560c6` in
SDK `rom_pbus_force_test`. The ELF bytes identify this as the store to the
same control address, now attempting a packed transfer rather than the initial
mode read. Its generic `firstInvalidAccess` key is **absent**; the source-bound
store classification is reported separately and is not invented as a generic
MMIO-log entry. Both private flash copies change only NVS sector `0x9000`.
Station initialization, association, DHCP and packet acceptance remain false.

The frozen compatibility manifest preserves an inherited advisory
`cQtestCount=66`; the compiled registration list, actual TAP and route gate
require and prove **75**. The unused old caption is not a test oracle and was
not edited during execution. Future constructors must refresh advisory counts
from their selected source while retaining the original case unchanged.

## Next transfer/data contract

The SDK data reader copies an eight-byte selector table from `0x4026be40`:
`[0, 2, 4, 5, 7, 9, 11, 12]`. Its literal `0x402560ec = 0x18000169` is a
scaled address: multiplying by four yields `0x600005a4`. For the reviewed
register indices 0..7 and selectors 1..4, the software computes
`index = table[reg] + (selector == 4 ? 2 : selector - 1)` and reads
`0x600005a4 + 4 * (index / 3)`. The nine-bit extraction shift is zero for
index 12, otherwise `18 - 9 * (index % 3)`. This produces 32 source-derived
address/shift rows, not 32 observations of physical data. Caller domains
outside that inspected range are unqualified.

These facts identify a packed register window, but do not establish its reset
contents, which fields mirror writes, or which reflect analog status. The
debug-mode path tests data masks `0x184` and `6` under a separate MAC/PHY
condition. A future transfer model must explain those status inputs and the
command/completion relationship; accepting a command must not silently create
the requested calibration or readiness result.

The subsequent [default-off synthetic transfer subset](ESP8266_PBUS_TRANSFER.md)
is separately collected. It implements the checked alias geometry while
declaring write mirroring and zero wire latency as assumptions; this does not
retroactively give the mode-only checkpoint physical transfer qualification.
