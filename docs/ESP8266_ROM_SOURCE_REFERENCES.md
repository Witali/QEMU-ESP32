# ROM source, reconstruction and driver references

The ordered follow-up and pause/resume checkpoint are saved in the
[repository-review plan](ESP8266_REPOSITORY_REVIEW_PLAN.md). This catalog
records inspected sources; it does not mark the deeper review as complete.

This source review did not establish a complete, original vendor C source
release for the ESP8266 mask ROM. It found useful partial reconstructions,
annotated assembly and independent peripheral drivers. These categories must
remain distinct from original ROM source and from a verified silicon contract.
No external implementation is imported or executed by this reference update.

## Most useful ESP8266 candidates

| Reference / inspected revision | What is actually available | Use and limits |
| --- | --- | --- |
| [teatime-os](https://github.com/23watejona/teatime-os/tree/0cd0483f53f2210a2745c47980c0a5461e175d97), MIT license checked | Independent C/assembly ESP8266 bring-up; inspected [RF code](https://github.com/23watejona/teatime-os/blob/0cd0483f53f2210a2745c47980c0a5461e175d97/src/device/wifi/wifi_rf.c), [PBUS init](https://github.com/23watejona/teatime-os/blob/0cd0483f53f2210a2745c47980c0a5461e175d97/src/device/wifi/wifi_pbus.c), [clock init](https://github.com/23watejona/teatime-os/blob/0cd0483f53f2210a2745c47980c0a5461e175d97/src/device/wifi/wifi_clk.c) and [register definitions](https://github.com/23watejona/teatime-os/blob/0cd0483f53f2210a2745c47980c0a5461e175d97/src/include/wifi_regs.h) | Strong candidate for comparison of initialization ordering and register use. It is an independent driver, not proof that original ROM source was recovered. Its physical-behavior claims are not independently qualified here. |
| [pvvx/esp8266web](https://github.com/pvvx/esp8266web/tree/0de8a993c04ea6c8dfdef391dd1a1e7fec6466da) | Partial alternative SDK C under [info/libs/phy](https://github.com/pvvx/esp8266web/tree/0de8a993c04ea6c8dfdef391dd1a1e7fec6466da/info/libs/phy), [SDK notes](https://github.com/pvvx/esp8266web/blob/0de8a993c04ea6c8dfdef391dd1a1e7fec6466da/app/sdklib/README.md), and [ROM PHY declarations](https://github.com/pvvx/esp8266web/blob/0de8a993c04ea6c8dfdef391dd1a1e7fec6466da/include/bios/rom_phy.h) | The inspected `phy_chip_v6.c` identifies itself as an alternative `libphy.a` SDK file; several interesting routine names are comment-only entries, not implementations. SDK notes retain proprietary archives. Root Unlicense does not establish rights to every vendor-derived file. No complete ROM C source is established. |
| [trebisky/esp8266 bootrom](https://github.com/trebisky/esp8266/tree/0c6011451cb06de4c047147022a8e7ec741a28d5/reverse/bootrom) | Author's annotated disassembly project; its README points to `boot.txt`, with symbols and postprocessing tools | Useful assembly cross-reference, not reconstructed complete C. Match ROM bytes/revision before relying on addresses or annotations. A suitable per-file reuse license was not established in this review. |
| [C reconstruction of Cache_Read_Enable](https://richard.burtons.org/2015/08/07/c-version-of-cache_read_enable-for-esp8266/) | A specific reconstructed ROM routine, including register operations for flash/cache mapping | Concrete partial C example. Not an entire ROM source tree; no code copied, and a reuse license was not established from the inspected article. |

## New register cross-reference

The inspected `teatime-os` register header gives these community names:

| Address | Name in that header | Status in our work |
| --- | --- | --- |
| `0x60000594` | `PBUS_CTRL` | Our ROM review establishes command-word accesses; broader behavior is unimplemented |
| `0x60000598` | `PBUS_CFG` | [Our exact SDK RMW approximation](ESP8266_RF_INIT_FIELD.md) is already tested independently of this newly found name |
| `0x6000059c` | `PBUS_CFG_MIRROR` | Not implemented or qualified from this reference |
| `0x600005a0` | `PBUS_STATUS` | [Our PBUS word](ESP8266_PBUS_WORD.md) preserves the ROM-polled bit31; no synthesized completion |
| `0x600005a4` | `PBUS_READ_WINDOW` | Our ROM review identifies a packed-data base; no hardware engine implemented |
| `0x3ff20c70` | `MAC_PHY_CTRL` | The next actual station read barrier; contract remains unimplemented |

`wifi_pbus.c` performs timing/configuration RMW operations; its sequence is
broader than the one currently admitted by our exact SDK profile. These names
and comments are candidate explanations, not confirmed Espressif field/reset
specifications. Do not import its readiness flags, timing, reset constants or
calibration results merely because the addresses match. No model behavior was
changed after qualification in response to this source search.

## Helpful references that are not original C source

* [jcmvbkbc/esp-elf-rom](https://github.com/jcmvbkbc/esp-elf-rom) supplies an
  ESP8266 ROM blob-to-ELF converter and symbols. It is the already recorded
  provenance source for our retained ROM; wrapping or symbolizing a binary
  does not recover its original C.
* [Espressif esp-rom-elfs](https://github.com/espressif/esp-rom-elfs) publishes
  ESP32-family ROM ELFs. Its README explicitly distinguishes these object
  files from open-source ROM code and specifies Apache-2.0 object-form use.
  That does not establish an ESP8266 C release or relicense a different raw
  ROM image.
* [esp32-open-mac](https://github.com/esp32-open-mac/esp32-open-mac) is an
  independent ESP32 Wi-Fi driver/hardware-reference project. Its chip scope
  and external dependencies must be checked before any ESP8266 adaptation.

ESP8266 documentation remains the first authority, followed by verified local
SDK/ROM instructions and contextual board evidence. External reconstructions
can guide hypotheses and test selection; they cannot silently broaden a tested
model contract. Our complete, byte-verified local listings remain linked from
[ROM comparison](ROM_COMPARISON.md).
