# BLE NimBLE external transport source review

This independent source review supports the resumed BLE keyboard work. It is
not a compiled configuration, an SDK initialization result or a guest PASS.
The isolated model lane remains the sole implementation/test launcher.

## Exact sources

The firmware reference is immutable commit
`d44a6b4076dda9e999485e06324d925e6c54d21d`. Read Git exports rather than the
owner's mutable BLE menu worktree. The local ESP-IDF v6.1.1 installation has
no independently established Git identity; the accompanying
[review manifest](validation/ble-nimble-transport-review-20261227.json)
pins the reviewed SDK and firmware files by their actual bytes.

## Supported selection and preserved admission

The pinned NimBLE Kconfig enables `BT_NIMBLE_TRANSPORT_UART` when
`BT_CONTROLLER_DISABLED` is selected. Its port defaults to UART1, so the
diagnostic guest must explicitly select UART2. The CMake branch then includes
the real UART transport, H4 parser and ESP-IDF UART HAL instead of VHCI.
`esp_nimble_cfg.h` maps the selected port/baud/parity/flow-control options.
The exact resolved SDK configuration, UART pins and compiled source selection
remain a separate review gate.

In `nimble_port_init`, internal controller initialization is conditional on
`CONFIG_BT_CONTROLLER_ENABLED`; `esp_nimble_init` still runs the real host
and external transport initialization in the controller-disabled path. The
physical firmware currently initializes the internal controller explicitly
before that host call. Its diagnostic overlay therefore needs a named
external-controller start selection, reviewed by the firmware owner before
compilation. The existing Classic MiniBoot adapter is not a NimBLE adapter.

The immutable firmware's `secure` function requires encrypted and
authenticated connection state with a 16-byte key before HID open and input.
Its encryption callback terminates rejected admission, and its generated SDK
HID port releases open only after the same admission. Keep SC-only, MITM,
bond/store and callback handling intact. NVS initialization errors must remain
visible; no erase or successful initialization stub is part of the guest.

## Wire and lifecycle controls

The real SDK startup resets HCI, reads version/commands/features, sets event
masks, obtains buffer sizes and reads the controller address. Test these
transactions against truthful advertised capabilities; do not return success
for unknown commands to force host readiness.

The pinned UART HAL sends each byte with `uart_tx_chars` without checking its
return, reads UART events into a fixed 1024-byte buffer, and waits for its RX
task during close. These are source-review boundaries to observe with actual
packet sizes and finite guest shutdown; they do not demonstrate an emulator
or SDK fault. Establish transport/FIFO/parser/reset ownership before changing
either implementation.

HOGP section 4.8.1 places Report ID insertion/removal in the host translation
layer. The GATT Report value consequently contains the report payload; Classic
HIDP framing must not be reused for HIDS notifications. Section 6.1 requires
encrypted HID values; the firmware's stricter admission above remains active.
See the [official HOGP specification](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/HOGP_v1.0/out/en/index-en.html)
and the model lane's separately pinned HIDS contract.

A public synthetic pre-provisioned store/re-encryption fixture can witness
real host admission only when explicitly selected and tested with missing/
wrong fixture and rejected encryption controls. It does not complete first
pairing, SMP, cryptographic or radio interoperability. The exact configuration,
source dependencies, HIDS implementation, normal-ROM/MTD guest and existing
ESP32/ESP32-C3/ESP32-S3 regressions remain pending.
