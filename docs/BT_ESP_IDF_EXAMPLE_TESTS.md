# ESP-IDF example compatibility tests

The human requested official SDK keyboard examples as test candidates during
the synthetic profile qualification. This is a source audit and a concrete
follow-on test plan. It does not change the frozen QEMU implementation
`642099902c74e8847261b297934a675ce8bb3615`, or claim an SDK guest has run.

## Official examples

| ESP-IDF v6.1.1 example | Useful independent coverage | Current execution boundary |
| --- | --- | --- |
| [bluetooth/esp_hid_host](https://github.com/espressif/esp-idf/tree/v6.1.1/examples/bluetooth/esp_hid_host) | Keyboard/mouse discovery, connection, HID input callbacks, disconnect and battery events | Default config uses Bluedroid dual mode, vendor controller initialization, SDP/descriptors for Classic and HIDS/GATT/security for BLE. It is not an unmodified positive guest for the current fixture. |
| [bluetooth/esp_hid_device](https://github.com/espressif/esp-idf/tree/v6.1.1/examples/bluetooth/esp_hid_device) | Companion HID report/map reference and synthetic input vectors | Device role; its controller/advertising/security path is not implemented by simply running this host-oriented diagnostic backend. |
| [bluetooth/nimble/blecent](https://github.com/espressif/esp-idf/tree/v6.1.1/examples/bluetooth/nimble/blecent) | Central discovery, GATT read/write and notification client | Candidate for public LE sensor/data testing after selecting its documented external UART HCI transport and adapting its service/characteristic selection. Host initialization command coverage must be measured independently. |

The [official HID Host API guide](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32/api-reference/bluetooth/esp_hidh.html)
identifies `esp_hid_host` as the host demonstration for keyboards and mice.
No separate Boot-only Classic keyboard host example was found in the inspected
installed `examples/bluetooth` tree. Example code is a compatibility reference;
the [Core/HID normative contracts](BT_DEVICE_PROFILES.md) remain authoritative.

## Verified source seams

Installed version-labelled bundle: `local_tools/esp-idf-v6.1.1` in the firmware
project. It has no independent Git repository at that root: a `git rev-parse`
there resolves the containing application repository. That application commit
must not be presented as the SDK identity. The [file-level inventory](validation/bt-esp-idf-examples-20261227.json)
pins the actual audited SDK files by SHA256 without copying their contents or
published example addresses into this repository. No SDK file was edited.

`esp_hid_host_main.c` initializes NVS (with an erase fallback), calls
`esp_hid_gap_init()`, registers the HID host callback and starts discovery.
`esp_hid_gap.c:init_low_level()` calls vendor controller init/enable before
starting the host in both inspected Bluedroid and NimBLE branches. A QEMU
chardev supplies bytes; it does not emulate that controller MMIO/ROM sequence.

The installed `components/esp_hid/src/bt_hidh.c` recognizes Boot keyboard
Report ID1 plus eight USB bytes, and Boot mouse ID2 plus three USB bytes. It
removes the Bluetooth report ID before delivering application input fields.
These minimal lengths independently agree with the QEMU wire tests. This SDK
branch's exact-length check does not replace HID1.1.2's allowance for appended
Boot fields: the existing firmware host tests must retain that normative case.

The same Classic component defaults to Report Protocol and obtains/parses HID
descriptors. The current QEMU Classic fixture supplies Boot channels only and
has no SDP/descriptor server. Its public LE sensor/data services are not the
HID service0x1812 and supply neither Report Map nor SMP. Enabling an SDK HID
option therefore does not by itself create a valid test of those absent paths.

The installed NimBLE Kconfig exposes `BT_NIMBLE_TRANSPORT_UART`, conditional on
`BT_CONTROLLER_DISABLED`, with a UART-port selection. This is an official seam
worth evaluating for a separate LE guest. It is not proof that the HID example's
own init wrapper respects that selection, or that the fixture implements every
mandatory host-startup command. The classic ESP32 UART2 mapping is already
verified; C3/S3 transport mappings/configurations require their own checks.

## Finite test stages

1. **Current executable qualification (PASS):** unchanged synthetic-v1 keyboard
   and new profile UART2/QMP controllers, both QEMU-linked units and the
   existing ESP32/C3/S3 regressions passed the collected 69-invocation
   [candidate selection](validation/bt-device-profiles-qualification-20261227.json).
   The fixed Boot vectors agree with the audited SDK input boundary. This
   executes the QEMU model, not ESP-IDF.
2. **Stable keyboard adapter guest:** the firmware owner supplies its separately
   named QEMU-only UART2 adapter, retaining physical VHCI as default. Freeze
   source, SDK inputs, image, transport bounds and finite reset/credit/input
   scenarios. This exercises the existing MiniBoot protocol; it must not be
   reported as unmodified `esp_hid_host` execution.
3. **Official host compatibility witness:** preserve the upstream example and
   its licenses; prepare a separate guest configuration/adapter with explicit
   synthetic peer selection. Trace the real host startup and discovery commands
   against a separately pinned candidate. Stop at the first unsupported command
   or profile operation and retain it as an incompatibility result. A build-only
   result or a stubbed successful initialization is not an end-to-end pass.
4. **Positive SDK integration:** requires the independently reviewed missing
   transport/profile work identified by that witness. Classic SDP/Report-mode
   or BLE HIDS/security support is a new scope; it must not be silently added to
   the current frozen build or simulated by accepting security without it.

For a future LE data/sensor guest, start with `blecent`, public test services,
the fixed synthetic address, MTU23, read/write/notification and disconnect/reset
cases. Preserve its real HCI/ATT host code. Do not weaken physical security to
make a public diagnostic service connect. No real pairing, radio or physical
keyboard interoperability claim follows from a synthetic guest.

The examples' default logs include peer identity, pairing-related values and
raw HID data. An adapted test must use fixed synthetic fixtures and aggregate
receipts, suppressing those raw logs and automated discovery of real devices.
NVS erase fallback is permitted only on a disposable guest image, never on a
physical/user image as an incidental test action. No SDK compile, firmware flash,
physical port operation, install or publication was started by this source audit.

The example source headers declare Unlicense/CC0-1.0; the HID component declares
Apache-2.0. Keep the applicable source notices and license files if code is later
copied or adapted. This audit copies no vendor implementation into QEMU.
