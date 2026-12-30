# ESP8266 physical/QEMU station checkpoints

The [collected result](validation/esp8266-physical-wifi-checkpoints-20261230.json)
runs an explicitly instrumented derivative of the official station example
from ESP8266 RTOS SDK `89a3f254b63819035f65d9c5dcdae8864f1a6a8a`.
SDK libraries and real Wi-Fi calls remain unchanged. It is a diagnostic
derivative, not an unmodified-example claim.

| Boundary | Physical ESP8266 | Retained QEMU model |
| --- | --- | --- |
| Checkpoints | 20 records, including the intact initial record recovered offline | Six records through `before_wifi_init` |
| `esp_wifi_init` and `esp_wifi_start` | Both return `ESP_OK`; stop/deinit also return success | Initialization stops at the unsupported read below |
| RTC `0x60000710` | Matches QEMU in all six common early phases | Six matches |
| CPU-selector word | Matches QEMU in all six common early phases | Six matches; this is not a measured clock frequency |
| SDK RF word `0x600005e8` | Different in the six common phases | Explicit synthetic initial input `0`; initial conditions differ |
| SDK RF word `0x600005a0` | Sampled after successful start | No value supplied; 32-bit read faults at PC `0x402581c2` |

The new linked PC is `chip_v6_rf_init +0xaa`. The diagnostic source changes
link addresses; the earlier ordinary station image's PC remains its original
evidence. The missing access is inside the driver called by `esp_wifi_init`,
before that call returns. The known unsupported word is intentionally sampled
by the diagnostic code only after successful `esp_wifi_start`, so it does not
create an earlier observer-induced fault.

The model's RF initial input was selected before the physical observation and
was not tuned to reproduce its word. A raw difference is not, by itself, a
register-semantics diagnosis. No physical value is copied into a reset default,
and no clock, calibration, ready signal, interrupt or connection is fabricated.
ESP8266-specific documentation remains the primary authority.

## Original firmware restoration

A fresh, complete 4 MiB preimage was read and checked before the first write.
Only the 2 MiB diagnostic span was programmed; the upper span was checked
before booting it. After the observation, the entire original 4 MiB was
restored, checked by device checksum and fully read back for SHA256 equality.
Persistent Flash-status bits were also checked. The low-level write sequence
preserves image bytes exactly; it does not use high-level header rewriting to
change the original image's advertised Flash size.

Verification precedes the final normal-boot reset request. That request is not
proof of a subsequently booted application. Serial/process ownership closed
naturally, without timeout, forced cleanup or a second recovery owner. The
preimage, UART, raw register table and all private recovery fingerprints remain
local and ignored; none is included in Git.

## Initial-frame collection negative

The first strict collector returned a negative: the initial UART record shared
its line with boot output around the 74880-to-115200 baud transition. The other
nineteen records and the completion marker were present; the firmware had
successfully initialized/started Wi-Fi. Its original negative receipt and raw
bytes remain unchanged, and restoration still completed.

A separate offline projection accepts only one intact sequence-0 `app_enter`
record with success status, a complete fixed field format and a prefix no
larger than 4 KiB on the first line. Later-line, duplicate, corrupt, ambiguous
and overlong candidates are rejected. The nineteen earlier records remain
identical. No reflash or new device execution was needed for this recovery.

The [offline decoder](../tools/parse_esp8266_wifi_checkpoints.py) prints only
counts and writes values to an explicitly supplied fresh local file:

```text
python -B tools/parse_esp8266_wifi_checkpoints.py --uart <local-uart-file> --out <new-local-output> --recover-initial-boot-prefix
```

Eight synthetic controls pass in ordinary Python and eight with `-O`.
Required decoding checks use ordinary exceptions. A completion-marker field
alone is not SDK, connection or full-test acceptance.

## Reproduction scope

The exact tested [translation unit](../tests/fixtures/esp8266-sdk-station-checkpoints/station_example_main.c)
and [forced-include synthetic configuration](../tests/fixtures/esp8266-sdk-station-checkpoints/station-config.h)
are retained as fixtures, with their original CC0 example notice. They were
linked against read-only qualified SDK components; six serial commands built
the app and metadata, archived/linked, packaged and composed its image. This
was not a fresh full SDK rebuild or a new QEMU build system.

The derivative selects RAM Wi-Fi storage, one retry, a 15-second wait and actual
stop/deinit calls. The fixed synthetic WPA2 target did not establish a real
connection. The same programmed 2 MiB payload runs in QEMU; the physical upper
2 MiB and device factory state were not cloned. Samples are non-atomic and UART
output perturbs timing. Association, DHCP, packet exchange, radio/clock accuracy
and yoRadio remain unqualified. Emulator source, installed runtimes and other
chip models are unchanged by this experiment.
