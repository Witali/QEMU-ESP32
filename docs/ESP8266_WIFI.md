# ESP8266 official SDK Wi-Fi station bring-up

The unchanged official station example at SDK revision
`89a3f254b63819035f65d9c5dcdae8864f1a6a8a` previously reached `app_main`
and faulted on the 32-bit read at `0x3ff20e44`, in `esp_random +6`.
Its [original result](validation/esp8266-sdk-station-20261229.json) remains
immutable. No association, DHCP or packet exchange was accepted.

## Reuse from the existing ESP32 models

| Existing implementation | Reuse boundary for ESP8266 |
| --- | --- |
| `hw/misc/esp32_rng.c` | A separate sysbus instance supplies the reviewed 32-bit random-word contract at the ESP8266 address. Reads retain the existing implementation; the shared write endpoint now safely rejects unsupported writes without consuming entropy. |
| `hw/xtensa/esp32.c` | Its `open_eth` Ethernet device is a different guest interface; it does not implement the ESP8266 SDK Wi-Fi controller. |
| `hw/net/esp32c3_wifi.c` | MAC MMIO, DMA descriptors and IRQs are chip-specific. The C3 descriptor reconstruction uses a different RAM region; RX metadata and cause bits need independent ESP8266 evidence. |
| C3 frame/AP/interface/link helpers | Existing 802.11 frame construction, virtual peer state, queues, link scheduling and QEMU `NetClient` transport are useful future shared infrastructure after the ESP8266 frontend contract is established. Current helpers still depend on C3 state types. |
| C3 DHCP helper | Packet parsing and lease state are separate from MAC/DMA. Reuse must preserve wire transactions, selected-server/transaction validation and actual packet-based completion. |

In the reviewed C2/C3 path the firmware performs MMIO/DMA and receives
interrupts; the model then processes frames and communicates with its network
backend. It does not intercept guest ROM network calls to return fabricated
connection results. The generic `Esp32_WLAN_*` function names are host model
functions, not evidence of an ESP8266 ROM ABI.

## First source correction: WDEV_RAND

The bound official SDK `eagle_soc.h` defines `WDEV_RAND` as
`WDEV_COUNT_REG + 0x244`, hence `0x3ff20e44`. Its `hw_random.c` combines the
register word with SDK-maintained `adc_rand_noise`. The
[official API](https://docs.espressif.com/projects/esp8266-rtos-sdk/en/latest/api-reference/system/system.html#_CPPv210esp_randomv)
describes a random 32-bit result. SDK source remains unmodified.

The source candidate maps one new instance of the existing ESP32 RNG device
to that address. It uses `qemu_guest_getrandom_nofail`, retaining QEMU's
normal host entropy and record/replay integration. No fixed-value substitute,
custom random algorithm, ROM patch or skipped SDK call is introduced. Explicit
QEMU `-seed` is used only by the reproducibility test; station diagnostics
retain normal entropy.

**OUR APPROXIMATION:** the model supplies random words without emulating the
physical analog/RF entropy source, its clock coupling, health/status or latency.
Only the SDK's aligned 32-bit read contract is established here. Other accesses
inherit the existing generic RNG device policy, rather than a claimed ESP8266
hardware specification. No other Wi-Fi register, reset domain or DMA layout is
inferred from the ESP32 device name.

The ESP8266 source-set entry also includes the existing RNG source so an
ESP8266-only configuration does not depend on enabling ESP32. Meson's pinned
source set uses an ordered set: enabling both chips retains one identical
source/object, with the existing ESP32 ordering unchanged.

## Collected mapping build and historical pause

The human paused this continuation after the source/build stage. Both changed
C translation units and both ordered links completed successfully, with
unchanged frozen inputs, natural process collection and no timeout or forced
cleanup. The actual pinned Meson source-set check passed all four ESP32/ESP8266
selection combinations. The [saved build-only checkpoint](validation/esp8266-wifi-rng-checkpoint-20261229.json)
does not qualify the model at runtime. Installed emulators remain unchanged.

At that pause, three successor packets were prepared but **NEVER RUN**: the
fresh affected-model compatibility graph with the new 58th C test, the unchanged Hello World restart
regression at +/-2%, and the new official station diagnostic. The new C test
covers deterministic seeded words, read-only writes, RNG continuity across
digital reset and WDEV timer/IRQ isolation. At that point it had compiled but
had not executed.

## Resumed qualification: RNG and complete Hello World pass

After explicit resumption, the first C-test attempt rejected an unnamed IRQ
interception request. The WDEV timer exports the named `sysbus-irq` output;
the fixture now requests that exact output. The next attempt reached the RNG
write checks and exposed a host access violation: the existing shared device
had a read callback, but neither supported write callback. These two negative
attempts remain retained; neither is relabeled as a successful run.

The focused shared correction adds only an error-returning `write_with_attrs`
endpoint. It returns `MEMTX_ERROR` without changing state or drawing random
bytes. Read, seed, replay, access-width policy, reset and mapping contracts
remain unchanged. A new classic ESP32 test compares two identical seeded read
streams, inserting unsupported writes into one of them. QTest discards the
transaction result: this test proves survival and stream preservation, not
observation of `MEMTX_ERROR` or guest CPU exception delivery.

The [new qualification](validation/esp8266-wifi-rng-write-20261230.json)
passed both translation units/two links and all fifteen runtime controllers:
the new classic ESP32 test followed by the original fourteen ESP8266/ESP32/C3/S3
controllers. All 58 ESP8266 C tests, 252 SPI transfers and seventeen controller
cases passed. A separate unchanged Hello World run passed actual cold/warm
ROM entry, two greetings and all eleven +/-2% virtual-time delay checks;
maximum absolute error was 0.039983%. No installed emulator was replaced.

## Current station boundary: SAR control and incomplete collection

The new unmodified station guest progressed beyond the original RNG fault
and reached `phy_get_bb_evm +16`, PC `0x40104bc8`. The saved register dump and
linked instruction identify a 32-bit store of `1` to `0x60000d48`. The SDK
reads that word, sets bit 0, then reads it again and clears bit 0. The current
opt-in SAR approximation accepts zero and the previously observed restart
bit-1 pulse; it rejects this new bit-0 write. The function name and observed
sequence do not establish a silicon EVM-capture contract or measurement value.

The guest repeatedly panicked and rebooted. Collection then failed at the
unchanged QMP helper's sixteen-event boundary; QMP quit was not accepted and
the inner guest exited 1. The outer owner collected naturally with unchanged
inputs and no remaining processes. This is an actual negative diagnostic,
not a clean station run, association, DHCP or connectivity result. No identical
retry was made. The panic prefix and collection failure remain separate facts.

Next: establish the bit-0 control and following data-read contracts from the
actual SDK/ROM and public references, label any model assumptions explicitly,
and prepare a bounded observer that handles this expected reboot prefix
without removing protocol, deadline or closure checks. Qualify a fresh source
and product successor before another guest; retain the original station image,
private Flash, synthetic configuration, normal entropy and no host NIC/radio.

Implementing this register alone cannot establish Wi-Fi driver initialization,
scanning, association, DHCP or connectivity. Those require an actual ESP8266
MAC/PHY-control/IRQ/DMA frontend and qualified packet transport.
