# ESP8266 MAC/PHY software-control word at 0x3ff20c70

This is an independent, default-off SDK readback subset, not a radio model.
The [source reuse matrix](ESP8266_SOURCE_REUSE_MATRIX.md) records the checked
instructions, external source scope and remaining repository work.

## Checked contract

The retained diagnostic ELF from official SDK `89a3f254` loads absolute
`0x3ff20c70` through literal `0x4025627c`. `chip_v6_rf_init` reads at
`0x402581f4`, ANDs with `-3` at `0x402581f8` and stores at `0x402581fe`.
This is `word & ~BIT(1)`, preserving every other bit. The ordinary station
has a different link layout: its prior first read fault is PC `0x40257d24`.

Mask ROM `rom_pbus_debugmode` uses literal `0x40006a94=0x3ff20a00` plus
offset `0x270`. The load at `0x4000739e` and bit1-clear branch at
`0x400073a1` independently identify this word and a conditional PBUS wait-path
test. These instruction encodings and address joins were checked against
the retained ELF/ROM bytes; no firmware was executed for that inspection.

The pinned `teatime-os` header calls the word `MAC_PHY_CTRL` and bit1
`MAC_PHY_RF_UP`. Its actual `reg_util.h` macros clarify that UNMASK clears
and MASK sets a bit. Its `rf_init` clears this bit after the same PBUS RMWs;
other RF paths set it later. That is useful corroboration, not a vendor field
specification. `rom_tx_mac_enable/disable` access different registers and
must not be used to invent this word's effects.

## Explicit approximation

| Startup property | Default | Meaning |
| --- | --- | --- |
| `mac-phy-control-approx` | `off` | Enable the separate four-byte region |
| `sdk-mac-phy-control` | `0` | Declared synthetic initial word; does not enable the region |

**Our approximation:** aligned 32-bit reads return the current software word;
writes accept idempotence or the exact SDK bit1 clear. All other guest changes,
including setting bit1, and unsupported widths return a transaction error.
Reset restores the configured input by model policy. Zero is not a measured
silicon reset value. QTest observes nonmutation/readback, not `MemTxResult`
or CPU fault delivery.

The word is appended to the existing private PHY configuration device and
mapped by the ESP8266 board. Its state is independent of the WDEV timer,
counter, pending events, TSF, DPORT masks and NMI. No RF-ready transition,
PBUS completion/data, calibration result, IRQ, frequency change or CPU reset
is synthesized. Previous MMIO indices and profile defaults stay unchanged.
There is no ROM/SDK interception, external code import or installed-runtime
replacement.

The isolated station controller accepts:

```text
--mac-phy-control-approx --sdk-mac-phy-control 0
```

It records the explicit input and approximation and keeps physical MAC/PHY,
association, DHCP and packet qualification false. Existing default-disabled
faults are preserved.

## Collected qualification

The [task-owner collected result](validation/esp8266-macphy-control.json)
binds the actual new Xtensa and C-test products to the tested source bodies.
All eighteen compatibility controllers pass, including 72 ESP8266 C cases
without skips and the existing ESP32/C3/S3 checks. Seven other products are
explicitly retained; the RISC-V executable was not rebuilt. Thirty observer
controls pass in ordinary and optimized Python.

The unchanged Hello World completes eleven delays within +/-2%, application
restart, two ordered ROM entries and two greetings. The maximum absolute
virtual-delay error is 0.039983%; physical and host-paced accuracy are separate.
Without this profile the clean station diagnostic retains read32 `0x3ff20c70`,
PC `0x40257d24`. With the profile and fixed synthetic input `0`, it advances
to read32 `0x60000594`, PC `0x40256d61`. Both private flash copies change only
the SDK NVS sector `0x9000`. All owners close naturally with unchanged inputs.

The next boundary is a PBUS command-word access. Its command/status/data
relationship needs its own SDK/ROM contract; passing this latch does not
establish PHY calibration, station initialization, association, DHCP or packets.
This collection was performed by the task owner, without independent review.
