# ESP8266 reuse of existing project devices

Source review, 27 December 2026. ESP8266 implementation source is
`c404bf9500ea5298f770f4fe0042df4490b38a93`, on its original QEMU 9.2.2 base.
Current main was read at `6306d247fb6ef509835fde9bf8fc31c2a9c2190e`.
This review does not merge that newer source or replace frozen products.

The project's own device improvements are reusable assets. Prefer instantiating
an existing device or using its established interface over reimplementing it.
Chip register frontends and reset/clock/IRQ contracts still require comparison.

| Component | Concrete source evidence | ESP8266 decision |
| --- | --- | --- |
| CPU | Existing `target/xtensa/core-lx106.c` and Xtensa TCG; ESP32 uses LX6, S3 LX7, C3 RISC-V. | Already reuse LX106/TCG unchanged. Do not reuse another chip's core, timing assumptions or interrupt routing. |
| External SPI NOR | [m25p80](../hw/block/m25p80.c) contains the project's WEL/WIP, protection interval, WP pin and virtual busy-time work, plus multiple JEDEC parts. Main also carries newer manufacturer/dummy-phase fixes. | Reuse the actual existing SSI flash device. Select a declared part matching image capacity. Preserve this task's pinned source until a separately reviewed update; a repository update is not implicit build-input permission. |
| SPI transport | [SSI](../include/hw/ssi/ssi.h), `ssi_create_bus()`, `ssi_transfer()` and named CS lines are already used by ESP32/C3/S3 controllers. | Reuse bus, peripheral and CS infrastructure directly. Keep two ESP8266 controller instances and their state private. |
| SPI register frontend | ESP32 W0 is `0x80`; C3 SPI_MEM W0 is `0x58`; ESP8266 W0 is `0x40`. ESP8266 MOSI/MISO lengths are packed into USER1, unlike ESP32/C3 separate length registers. SLAVE/PIN offsets and count fields also differ. | A distinct ESP8266 MMIO frontend is necessary. Adapt verified transaction assembly/byte packing patterns; do not instantiate a whole ESP32/C3 controller behind an address offset. No change to existing controller defaults is needed. |
| Flash/cache relationship | Existing ESP8266 cache holds a readonly snapshot, with 1/2 MiB bank aliases. ESP32/C3/S3 cache models have different MMU/page/control contracts. `m25p80` may change its RAM storage even when its file backend is readonly. | Initial shared-flash scope must prevent program/erase traffic, including user-command bypasses. Use separate readonly block backends on the same node where permitted; do not attach one backend to two devices. Writable flash requires explicit cache coherence before admission. |
| UART | ESP32 UART and C3/S3 subclasses already reuse char backends and FIFO infrastructure. There are chip-specific thresholds, extra IRQs, memory registers, RX timing/defaults, and ESP8266 UART1 is TX-only. | Keep using QEMU char interfaces. Reuse transport/FIFO mechanisms when contracts match; replacing the currently qualified ESP8266 frontend with a shared base needs a separate reset/mask/timing review and regressions for its current subclasses. |
| FRC timers | [ESP32 FRC](../hw/timer/esp32_frc_timer.c) uses virtual time, APB frequency rebasing, an increasing counter and an alarm. ESP8266 FRC1 is a 23-bit down counter; FRC2 is 32-bit and has a separate alarm. The existing reset callback only restores the prescaler. | Reuse virtual-clock/timer arithmetic patterns. FRC2 is a closer candidate than FRC1, but direct reuse is not yet qualified: reset, load/rearm, wrap, divider and IRQ behavior must agree first. Do not change ESP32's timer to obtain ESP8266 behavior. |
| TIMG / system timers | ESP32/C3/S3 timer-group and system-timer register interfaces differ from ESP8266 FRC/WDT. | Reuse `QEMUTimer`, clock inputs and IRQ primitives; retain ESP8266 MMIO and event state. |
| RTC/reset/clock | ESP32/C3/S3 RTC controllers encode their own CPU reset/stall, clock and sleep fields. ESP8266 ROM accesses another layout and distinguishes hardware cause from SDK reset hints. | Reuse reset/clock APIs and lifecycle patterns. Do not transplant RTC fields, reset reasons, PLL-ready flags or sleep completion values. |
| Internal analog I2C | The project's ESP32 analog bridge uses APLL/BBPLL command locations and a chip-specific calibration-completion rule. This is distinct from external I2C. | Byte-register storage and command-decoding patterns are references; addresses, PLL behavior and completion values require an ESP8266-specific contract. It does not explain the unknown `0x60000d48` write by itself. |
| GPIO/IOMUX/IRQ | Existing GPIO, routing matrices and QEMU `or-irq` have usable connection patterns. Register layouts, GPIO16 RTC ownership and LX106 interrupt sources differ. | Already reuse qdev lines, sysbus and `or-irq`; keep ESP8266 registers/straps/IRQ mapping private. No ESP32/C3 interrupt matrix is required. |
| External SD/LCD/buttons | Existing SSI SD, ST7789/ILI9341, SSD1306, PCF8574/75 and board button models are separate peripherals used by this project. | Reuse those actual models later where electrical/protocol interfaces match the selected yoRadio build. Board wiring and chip SPI/software-I2C frontend remain separate work. |
| Networking | Existing host network backends and project network fixtures can support a declared virtual link. Chip Wi-Fi controller/radio registers and vendor binary compatibility are separate contracts. | Reuse host network infrastructure only behind an implemented ESP8266 frontend. An ESP32/C3 Wi-Fi model cannot supply ESP8266 vendor-controller compatibility by renaming it. |

The first flash increment should exercise JEDEC ID/status and known image bytes
through the existing `m25p80` SSI device, with the controller's documented data
packing and CS/IRQ/reset behavior. Test readonly enforcement at both dedicated
and user-command paths and verify cache data remains identical. Use synthetic
images before repeating the real ROM/SDK boot.

Before integration, inspect the exact shared-code scope and run the established
ESP32/C3/S3 regressions for affected contracts. Current ESP8266 test passes do
not substitute for that gate. Installed/consumer-pinned products remain outside
this implementation branch's promotion authority.

The first SSI reuse test exposed the project's existing opt-in
`m25p80.byte-dummy-cycles` contract: its default preserves clock-token
controllers, whereas ESP8266 sends wire bytes. Select this property only on
the newly created ESP8266 flash instance; changing its shared default would
break the compatibility requirement.

A separate main-owner read-only review at the pinned main revision found no
independent project evidence for ESP8266 `0x60000d48`. ESP32 analog I2C uses
command offsets `0x0c/0x10`, with a specific APLL completion rule; C3 has a
PICSimLab-compatible ANA offset-`0x48` read value in another chip's region.
Neither establishes ESP8266 semantics. Retain that ROM fault until its own
contract can be justified; do not transplant either value or a readiness rule.

Collected reuse result: SPI Smoke03 passed all twelve ESP8266 C tests and
thirteen controller cases using the existing unchanged `m25p80`/SSI objects.
The flash instance alone selects wire-byte dummy mode. Tests include actual
flash data/status, whole-frame readonly enforcement, cache/file invariants,
reset and shared IRQ. This is a validated reuse boundary, not a claim that
ESP32/C3/S3 controller registers are interchangeable or that their full
regressions have been run on a proposed integration.
