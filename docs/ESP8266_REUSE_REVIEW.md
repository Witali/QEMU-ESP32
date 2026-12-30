# ESP8266 reuse from the ESP32 family

## Authority order

Official ESP8266 documentation, register descriptions and applicable errata
take priority over an ESP32-family implementation. Start with the
[ESP8266 Technical Reference](https://documentation.espressif.com/esp8266-technical_reference_en.pdf),
the bound official ESP8266 SDK headers/drivers and the actual local ROM.
SDK/ROM instructions establish software usage, not every hardware effect.
Physical observations must record the exact state and stimulus; a ROM-loader
snapshot is not an active-SDK or power-on specification.

Use [ESP32 documentation](https://documentation.espressif.com/esp32_technical_reference_manual_en.pdf)
and existing models as secondary references. Similar names, addresses, field
positions or product lineage do not establish equivalent reset, clock, IRQ,
DMA or analog behavior. Record conflicts and unresolved meanings rather than
overriding an ESP8266 definition or silently inventing a matching status bit.

## Source-bound reuse assessment

This table describes the selected local QEMU sources, not complete silicon
support. Existing source/body/product qualification remains attached to its
original checkpoint.

| Area | Reusable behavior or infrastructure | Boundary retained for ESP8266 |
| --- | --- | --- |
| CPU | Existing [LX106 core](../target/xtensa/core-lx106.c), TCG and QOM CPU infrastructure | Keep the LX106 configuration, exceptions and interrupt levels; do not substitute LX6/LX7 timing or registers. |
| RNG, already reused | A separate instance of [ESP32 RNG](../hw/misc/esp32_rng.c), using QEMU guest-random/replay and its read-only write rejection | The established SDK boundary is an aligned 32-bit read at the ESP8266-specific address; no additional entropy-quality or subword-silicon claim follows. |
| External NOR, already reused | Standard SSI chip select/byte transfers, existing NOR devices and block storage | Keep the [ESP8266 SPI frontend](../hw/ssi/esp8266_spi.c), cache mapping, command fields and array-write policy private. |
| SPI controller | Compare supported command/address/dummy/data phases and existing transfer tests | The ESP8266 data window starts at offset `0x40`; the [classic ESP32 header](../include/hw/ssi/esp32_spi.h) places `SPI_W0` at `0x80`. Matching controller names cannot supply the register map. |
| UART | `Fifo8`, character backends, backpressure/watch handling and IRQ helpers; both selected models use 128-byte FIFOs | Preserve the [ESP8266 UART](../hw/char/esp8266_uart.c) register/IRQ subset, UART1 transmit-only behavior, reset and untimed-console policy. The ESP32 model also exposes interrupt features outside that subset. |
| GPIO/IOMUX | QEMU GPIO endpoints and bounded bitfield helpers | Keep ESP8266 pad routing, GPIO0..15, sampled boot straps and GPIO16/RTC behavior tied to its documentation and private models. |
| Timers/reset | QEMU virtual-clock, timer and reset APIs | Keep ESP8266 FRC, WDEV and RTC dividers, retention and IRQ semantics; ESP32 Timer Group and clock-gate behavior are not automatic replacements. |
| Analog I2C/PHY | Structural patterns for command decoding and private per-instance state | [ESP32 analog I2C](../hw/audio/esp32_analog_i2c.c) implements its own command ports and APLL completion policy. [C3 radio](../hw/misc/esp32c3_radio.c) is an explicit compatibility subset with chip-specific poll values. Neither establishes ESP8266 `0x600005e8`, SAR or RF calibration semantics. |
| Wi-Fi data path | Standard QEMU NIC plumbing and, after contract separation, bounded 802.11/Ethernet framing and test-AP helpers | The actual network model in this tree is [C2/C3 MAC](../hw/net/esp32c3_wifi.c) with an explicit layout adapter and [NIC/AP backend](../hw/net/esp32c3_wifi_ap.c). ESP8266 MAC/DMA descriptors, addresses, IRQs and driver initialization still need an independent contract. |
| I2C/I2S/DMA | Existing buses, endpoint models, audio APIs and bounded descriptor-processing patterns | Inspect the official ESP8266 example and selected application first. External software I2C, internal analog I2C and DMA register layouts must not be conflated. |

The SPI window comparison agrees with the ESP8266 TRM Appendix 2 and the ESP32
SPI register descriptions. Similar UART FIFO size is useful evidence for
sharing mechanisms; it does not qualify the full device's timing or IRQ state
machine. No shared model or installed runtime changed for this review.

## Apply reuse without changing existing chips

Prefer an existing standard helper or device instance when its complete
consumed contract matches. Keep chip-specific MMIO and state in the chip's
frontend. Extract a shared helper only when there is a concrete second caller,
an explicit contract and meaningful affected-model regressions. Preserve
existing security bounds and all first negative evidence.

For the current [RF-init word](ESP8266_RF_INIT_WORD.md), no matching ESP32 field
contract is established. Its explicit initial input and source-shaped writes
remain an ESP8266 approximation. Do not import C3 forced poll values or ESP32
APLL completion as a way to claim radio readiness or connection success.

The next reuse target for networking is the common packet/NIC side, after the
ESP8266 driver reaches a source-bound MAC/DMA boundary. This does not replace
the actual official station or yoRadio firmware with a function hook or a
successful log message.
