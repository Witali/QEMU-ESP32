# ESP8266 source reuse matrix and MAC/PHY control contract

This is a source-bound review, not a claim that the external repositories or
the ESP8266 Wi-Fi stack are fully qualified. References and exact revisions
are in [the catalog](ESP8266_ROM_SOURCE_REFERENCES.md). The first pinned
MAC/PHY-specific pass is complete; broader RF/calibration and remaining
repository passes below stay explicit.
No third-party implementation code is copied into QEMU by this review.

| Source / actual inspected body | Observed contract and authority join | Disposition / test consequence |
| --- | --- | --- |
| teatime-os `wifi_regs.h`, `reg_util.h`, `wifi_rf.c` | `MAC_PHY_CTRL=0x3ff20c70`, community `RF_UP=2`. Its MASK macro ORs; UNMASK clears. `rf_init` clears bit1 after the PBUS status/config RMW; later RF paths also set it. Our SDK independently proves the initial clear, and mask ROM independently reads/tests bit1. | **Adapt the verified initial access contract**, not RF effects. Keep later bit setting a separate unqualified path. Test clear/idempotence, unrelated-bit preservation, unsupported changes and reset. MIT applies to the inspected project; no driver code is transplanted. |
| Retained mask ROM `rom_pbus_debugmode` | `l32r` literal `0x40006a94=0x3ff20a00`; `0x4000739e` loads offset `0x270`, followed by a bit1-clear branch at `0x400073a1`. This is a conditional PBUS wait-path read. | **Confirmed ROM access subset.** Comment the actual instruction; no reset value, RF state transition or ready/completion behavior follows from a read. |
| Retained SDK diagnostic `chip_v6_rf_init` | Literal `0x4025627c=0x3ff20c70`; read `0x402581f4`, AND `-3` at `0x402581f8`, store `0x402581fe`. Current ordinary station first-fault PC is `0x40257d24` in its different link layout. | **Confirmed RMW.** Accept a bounded software readback/clear-bit1 approximation, with explicit synthetic initial input; do not substitute a different linked address or claim silicon accuracy. |
| teatime-os `wifi_pbus.c` and `wifi_regs.h` | Configuration/mirror, command and status are distinct words. Its timing RMWs are broader than our current SDK-selected `0x60000598` and `0x600005a0` latches. Community READY bit30 is separate from ROM-polled BUSY bit31. | **Reference only beyond current contracts.** Never fabricate ready/busy transitions or copy timings to make initialization pass. Mirror/command/data need their own device-side evidence and tests. |
| teatime-os `rf_i2c.c` | Host address, byte packing, write bit24 and polled busy bit25 agree structurally with the reviewed ROM command bridge. Its bounded polling loop is guest-driver policy. | **Reference/test ideas.** Reuse neither guest busy loops nor their iteration bound as a QEMU hardware latency. Existing private SAR/I2C host/reset/error tests remain authoritative for the implemented subset. |
| teatime-os `wifi_clk.c` / RF clock call sites | Clock gates, analog setup and MAC/PBUS actions are ordered driver writes; hardware comments are reconstruction claims. | **Needs evidence** for new clock effects. Preserve CPU/RTC/WDEV frequencies and reset/IRQ behavior; no global time rescaling or synthetic calibration success. |
| pvvx `include/bios/rom_phy.h` | A ROM/RAM function table distinguishes PHY callbacks, PBUS callbacks and analog I2C methods. These are declarations, not the implementation bodies. | **Navigation/reference only.** Check the actual table target before claiming mask-ROM execution; SDK RAM replacements are possible. |
| pvvx `info/libs/phy/phy_chip_v6.c`, `phy.c`, `phy_sleep.c` | Alternative SDK C is partial. Many routine names in `phy_chip_v6.c` and sleep code are comment-only inventory entries; some sleep helpers have bodies. Root licensing does not itself establish rights to every vendor-derived part. | **Reference only / per-file review pending.** No whole-ROM/source-completeness claim or third-party archive import. Corroborate actual bodies against this SDK version before adapting anything. |
| ROM `rom_tx_mac_enable/disable` versus the candidate word | The inspected functions access base `0x3ff20a00` plus `0x294` (bit0) and `0x3e0`; those are not `0x3ff20c70` bit1. | **Reject a misleading name-based equivalence.** Do not map TX-MAC enable semantics onto this MAC/PHY control latch. |
| Existing `hw/timer/esp8266_wdev.c` | COUNT, event/ack, TX-status placeholder and TSF timer state/IRQ are implemented as separate existing regions. There is no control-word mapping at `0x3ff20c70`. | **Keep independent.** Append the PHY-side software word without changing timer/event/NMI logic; rerun the existing WDEV/NMI and full compatibility tests. |
| trebisky `reverse/bootrom` | README and file inventory were checked; `boot.txt` is an annotated listing. Full byte/revision/annotation comparison is not yet completed. | **Needs evidence.** No annotation or code import until the retained ROM bytes and function boundaries join. |
| Richard Burton `Cache_Read_Enable` reconstruction | A concrete C access sequence is available; a fresh opcode-by-opcode comparison and copying license decision are pending. Our existing cache/SPI tests already cover their qualified source. | **Reference only for now.** No cache rewrite or new SPI/DIO/QIO claim. |
| ESP32 open-MAC/QEMU and local C3 radio models | Related infrastructure and compatibility latches exist, but this review has not established ESP8266 descriptor layouts or radio side effects from them. | **Deferred source pass.** Reuse standard QEMU networking/IRQ infrastructure only when its contract matches; chip ancestry is not register evidence. |

## Proven ordering and remaining dependencies

```mermaid
flowchart LR
    A[SDK RF initialization] --> B[RTC and analog setup]
    B --> C[PBUS status/config RMW]
    C --> D[MAC-PHY bit1 clear]
    D --> E[Further SDK/RAM PHY callbacks]
    E -. unqualified hardware behavior .-> F[RF calibration and baseband]
    F -. remaining model work .-> G[MAC DMA and interrupts]
    G -. frontend absent .-> H[Station association DHCP packets]
    H -. application gate .-> I[Our actual yoRadio]
```

Solid arrows are checked software order around the current path, not proof
that hardware is ready. Dashed dependencies are not completed. The unchanged
Hello World boot/delay/restart qualification remains separate from networking.

## Implemented and collected device-side subset

The implementation uses a distinct, default-off `mac-phy-control-approx` property in the existing
private PHY configuration device, plus startup input `sdk-mac-phy-control`.
The address is a PHY/MAC bridge word; keeping its storage there avoids
coupling it to the already-qualified WDEV timer state. Append its MMIO index,
preserve previous mappings and accept aligned 32-bit readback, idempotence
and the exact SDK bit1 clear. Reject other guest modifications, including
bit1 setting, until their contract is qualified. Reset restores the declared
input by model policy; default input zero is not a silicon reset claim.

No RF-ready signal, PBUS result, calibration value, IRQ, TSF/RTC reset or
frequency change is manufactured. Component controls must cover synthetic
seeds with bit1 set/clear, unsupported changes/widths, property immutability,
reset and absence of fabricated event/time/reset effects. Actual products
have passed eighteen compatibility controllers, 72 ESP8266 C cases, full
Hello +/-2% and both official station diagnostics. See the
[collected contract and limits](ESP8266_MAC_PHY_CONTROL.md). The supplied-input
path now reaches read32 `0x60000594`; the absent profile retains `0x3ff20c70`.
A later first panic is a new boundary, not association or networking acceptance.

The preceding [PBUS mode subset](ESP8266_PBUS_CONTROL.md) is separately collected:
75 C cases/eighteen controllers, full Hello +/-2% and two station diagnostics.
It implements only control bit0 and the companion bit27 RMW pair. Its next
actual panic is the packed-command store, not the earlier initial read.

The new [synthetic transfer subset](ESP8266_PBUS_TRANSFER.md) separately
qualifies canonical mode1 commands and the SDK/ROM packed read geometry:
32 selections alias fourteen fields in five shared words, including the
index12/14 overlap and selector4 read alias. Mirroring force writes into that
window is explicitly an unverified physical assumption. Actual products pass
78 C tests, the eighteen old controllers, an actual-ROM component, five
startup rejections and full Hello +/-2%. No third-party driver body is copied.

At that checkpoint, the supplied-input station reached internal-I2C host 1, write32
`0x60000d04` at `0x4010481a`, block `0x62`, register 0. This is first-panic
register/SDK instruction evidence, with no generic MMIO record. Existing SAR
slots represent ROM hosts 0/2/4; the new odd host must not alias one of them.
Revisit `rf_i2c.c` only as corroborating software evidence, preserving actual
ESP8266 SDK/ROM priority and unknown physical analog effects. Driver startup,
MAC/DMA/IRQ, association, DHCP and packets remain unqualified.

The [host1 successor](ESP8266_RF_I2C_HOST1.md) now independently qualifies
that four-byte command endpoint and only block `0x62` registers 0/4/10/11 as a
default-off software byte register file approximation. It preserves the old host array,
clock and reset contracts, passes 81 C cases/composed compatibility/full Hello,
and proves one actual station completion before read `0x60009a2c` in `stop_dig_rx`.
SDK `rom_write_rfpll_sdm` actually targets block `0x63`/host0; no name-based
register transfer is made. Establish the new actual word's contract next,
using ESP8266 SDK/ROM and appropriately scoped board data before any analogy.

The [digital-RX successor](ESP8266_DIG_RX_CONTROL.md) completes that narrow
software-word pass. Exact SDK stop saves/clears bit19 at `0x60009a2c`; start
restores the argument after toggling bit0 at `0x60009b60`. ROM helpers modify
other fields of the latter word and `0x60009b64`, preserving SDK bit0. These
additional ROM paths remain unsupported, not imported as RF measurements.
No ESP32 register equivalence or third-party implementation is assumed.
The default-off readback subset passes 84 C tests, 25 compatibility rows,
actual byte-identical SDK leaf execution and full Hello +/-2%. Phase-correct
completion events retain the original default negative and support the enabled
RX write. The next actual station tuple is host1/block62/register1, not the
separately reviewed host0/block63 SDM helper. Initialization/networking/yoRadio
remain open.
