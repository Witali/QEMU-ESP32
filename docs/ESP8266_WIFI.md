# ESP8266 official SDK Wi-Fi station bring-up

The unchanged official station example at SDK revision
`89a3f254b63819035f65d9c5dcdae8864f1a6a8a` previously reached `app_main`
and faulted on the 32-bit read at `0x3ff20e44`, in `esp_random +6`.
Its [original result](validation/esp8266-sdk-station-20261229.json) remains
immutable. No association, DHCP or packet exchange was accepted.

## Reuse from the existing ESP32 models

| Existing implementation | Reuse boundary for ESP8266 |
| --- | --- |
| `hw/misc/esp32_rng.c` | A separate sysbus instance supplies the same reviewed 32-bit random-word contract at the ESP8266 address. Its implementation and existing instances are unchanged. |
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

## Collected build stage; execution paused

The human paused this continuation after the source/build stage. Both changed
C translation units and both ordered links completed successfully, with
unchanged frozen inputs, natural process collection and no timeout or forced
cleanup. The actual pinned Meson source-set check passed all four ESP32/ESP8266
selection combinations. The [saved build-only checkpoint](validation/esp8266-wifi-rng-checkpoint-20261229.json)
does not qualify the model at runtime. Installed emulators remain unchanged.

Three successor packets were prepared but **NEVER RUN**: the fresh affected-model
compatibility graph with the new 58th C test, the unchanged Hello World restart
regression at +/-2%, and the new official station diagnostic. The new C test
covers deterministic seeded words, read-only writes, RNG continuity across
digital reset and WDEV timer/IRQ isolation; it has compiled but has not executed.

Resume with the affected-model tests against the actual collected product, then
the unchanged Hello World regression and the station diagnostic. The latter
must use the original station image, private Flash and synthetic configuration,
normal unseeded entropy and no host network or physical radio. Record the next
actual invalid access and its linked SDK function, separately from clean
diagnostic collection. The old RNG fault remains the last executed station
observation; it has not yet been shown resolved by this candidate.

Implementing this register alone cannot establish Wi-Fi driver initialization,
scanning, association, DHCP or connectivity. Those require an actual ESP8266
MAC/PHY-control/IRQ/DMA frontend and qualified packet transport.
