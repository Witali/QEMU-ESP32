# Synthetic Bluetooth keyboard test backend

`bt-test` is an optional diagnostic H4 controller and Classic Boot-keyboard
fixture. It contains no Bluetooth radio, vendor controller firmware, pairing
algorithm or cryptography. Its public synthetic authenticated/encrypted/key-size
events exercise host admission decisions; they establish no cryptographic or
radio interoperability. There is no BLE, generic HID descriptor parser, NKRO,
SDP server, persistent bond database, virtual-cable implementation or real
keyboard capture in the default keyboard profile. The separate
[device-profile foundation](BT_DEVICE_PROFILES.md) documents explicit optional
mouse and LE fixtures; it preserves this synthetic-v1 keyboard contract.
HID_CONTROL operations, including Virtual Cable Unplug,
are outside this diagnostic subset and are silently ignored. The profile's
virtual-cable teardown transaction is not simulated as an ACL disconnect.

## Source boundary and compatibility

The reviewed base is `632760d825abbe87c54f1a4b1d2d07c564d74341`.
The classic machine has three UARTs; `hw/xtensa/esp32.c` realizes UART2 at
`DR_REG_UART2_BASE` (`0x3ff6e000`) and connects `serial_hd(2)`. The display's
existing ASCII keyboard bridge targets UART0. The diagnostic backend does not
modify those machine, UART, clock, reset or interrupt implementations. It is
absent unless explicitly selected. C3/S3 Bluetooth divider readback does not
provide a controller or Classic Bluetooth capability.

The inspected ESP-IDF v6.1.1 classic controller source initializes the PHY,
power domain and BT peripheral, then calls vendor controller routines in
`esp_bt_controller_init()`/`esp_bt_controller_enable()`. A character backend
cannot substitute for that MMIO/ROM path. Firmware must select a separately
named QEMU-only UART2 adapter, bypassing vendor initialization. The physical
VHCI adapter and its security policy remain the firmware owner's responsibility.
This QEMU change supplies no firmware adapter and changes no consumer contract.

## Normative references and test oracles

References were read on 27 December 2026. Packet layouts are bound to Bluetooth
Core v6.0 and HID Profile v1.1.2; the implementation is a documented subset,
not a conformant general-purpose Bluetooth controller/device.

| Official reference | Implemented contract and independent checks |
| --- | --- |
| [Core Vol 4 Part A §§2–3](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host-controller-interface/uart-transport-layer.html) | Length-delimited H4 types1/2 in, types4/2 out; arbitrary byte boundaries; no search for packet indicators inside payload. Virtual UART uses8N1; FIFO backpressure supplies transport pacing. Physical RTS/CTS behavior is outside the fixture. |
| [Core Vol 4 Part E §§4,5.4,6.27,7.3.1–2,7.3.38–40,7.4.5,7.7](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host-controller-interface/host-controller-interface-functional-specification.html) | One command credit, 128-byte controller ACL payload and one controller ACL credit. Credit events remain available when host ACL credit is exhausted. Host Buffer Size bounds outgoing fragments. Successful Host Completed Packets consumes no command credit and emits no event; invalid parameters return error 0x12. Disabled flow control or no connection ignores that command. Ordinary maskable events honor Event Mask; the terminal framing-fault Hardware Error is an explicit unmaskable diagnostic exception. HCI Reset preserves the current H4 packet. Command-map bits, discovery layouts and synthetic association outcomes have fixed wire expectations. |
| [Core Vol 3 Part A §§2,3.1,4–5](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host/logical-link-control-and-adaptation-protocol-specification.html) | Basic mode, signaling CID1, control PSM0x11 and interrupt PSM0x13, separate asymmetric channel MTUs, two-way configuration and HCI ACL reassembly. Signaling MTU64 is distinct from data MTU128. Validate the complete signaling frame before dispatch. Oversized frames produce one reason1 rejection using the first request identifier and supported MTU64; recognized responses alone are discarded. Unknown requests and invalid CIDs have separate rejection layouts. |
| [HID Profile1.1.2 §§3.1–3.3,4.1.2,5.2](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/hid_v1-1-2_1761240898/HID_v1.1.2/out/en/index-en.html) | Configure control, complete SET_PROTOCOL(Boot), then open/configure interrupt. A partial positive handshake cannot enable interrupt admission. Input is HIDP0xa1, Report ID1, modifier, reserved0 and six usages. Press/release/modifier fixtures use numeric usages. Keyboard ID2 is never emitted. GET_PROTOCOL and current-state Boot keyboard GET_REPORT are supported. Unsupported HIDP requests receive a handshake error; unsupported HID_CONTROL operations are silently ignored. |
| [QEMU invocation: chardev and serial](https://www.qemu.org/docs/master/system/invocation.html), [QMP/QOM](https://www.qemu.org/docs/master/interop/qemu-qmp-ref.html) | Explicit backend selection; existing `qom-set`/`qom-get` control properties. Local authoritative API implementations are `include/chardev/char.h`, `char-fe.c`, `qapi/char.json`, `qom/object.c` and `include/sysemu/reset.h`. Only write as many bytes as `qemu_chr_be_can_write()` admits; refill on `chr_accept_input`. |

## Transport and control contract: synthetic-v1

Add this serial/backend fragment to a task-owned classic ESP32 test launch,
with the separately built QEMU adapter firmware and an independent QMP channel:

```text
-serial stdio -serial null -chardev bt-test,id=bt -serial chardev:bt -monitor none
```

Serial entries are positional: UART0 console, unused UART1, UART2 H4. Do not
share or multiplex UART2 with the console, ASCII input or a physical serial
device. This is a new candidate executable feature, not an installed-runtime
option until separately qualified and authorized. Normal runs need no change.

Properties live at `/chardevs/bt`. These local experimental properties are
controlled using standard QMP, after `qmp_capabilities`:

```json
{"execute":"qom-set","arguments":{"path":"/chardevs/bt","property":"x-synthetic-scenario","value":"confirm"}}
{"execute":"qom-get","arguments":{"path":"/chardevs/bt","property":"x-synthetic-status"}}
{"execute":"qom-set","arguments":{"path":"/chardevs/bt","property":"x-synthetic-keys","value":"02 04 00 00 00 00 00"}}
{"execute":"qom-set","arguments":{"path":"/chardevs/bt","property":"x-synthetic-keys","value":"00 00 00 00 00 00 00"}}
{"execute":"qom-set","arguments":{"path":"/chardevs/bt","property":"x-synthetic-disconnect","value":true}}
{"execute":"qom-set","arguments":{"path":"/chardevs/bt","property":"x-synthetic-reset","value":true}}
```

Keys are exactly seven hexadecimal bytes separated by single spaces: modifier
mask and six Keyboard/Keypad usages. Zero entries are empty; nonzero entries
must be distinct and in4..223. Modifiers use the eight standard modifier bits,
not entries224..231. Each accepted write atomically enqueues a complete input
state; an all-zero state releases all keys. Invalid input, unavailable channels
or a full queue returns an error without replacing or dropping a queued state.
These properties are write-only. No real host keyboard is observed.

Scenario is configurable only while disconnected with drained queues and no
partial transport packet. `confirm` is the default: fixed public numeric
confirmation and explicit acceptance produce synthetic authenticated type5,
encryption-on and key-size16 results. `passkey` supplies a fixed public display
notification. `reject-connection`, `reject-auth`, `unauthenticated`,
`reject-encryption`, `short-key`, `reject-boot` and `busy-boot` provide controlled
negative/admission paths. `busy-boot` rejects the first Boot request as busy,
then accepts a retry. No security event demonstrates actual authentication.

HCI Reset restores controller defaults/session state while finishing any H4
packet already being delivered. Independent `x-synthetic-reset` also discards
partial H4 input/output and unsent queues. It preserves scenario and aggregate
counters, advancing `resets`. It does not reset another backend or manipulate
UART FIFOs. Coordinate it with the adapter: stop the protocol producer, reset
the controller, flush/reset UART2 FIFOs and the adapter's H4 parser, then start
with HCI Reset and one initial command credit. A guest/system reset resets this
controller as well. UART0 and other device state follow their existing policies.

There is no wall-clock timer, automatic repeat, random identity or radio
operation. Association/discovery results follow accepted commands immediately
in deterministic order, subject to UART and HCI credits. Host Completed Packets
must acknowledge every delivered controller ACL fragment when enabled.

## Bounds, failures and privacy

State is fixed-size with no allocation in the protocol core. There are16 event
slots,16 ACL SDU slots, a259-byte H4 parser, one current output packet, two HID
channels and a676-byte L2CAP assembly buffer. The672-byte assembly ceiling
handles default Basic-mode MTU before configuration; configured data MTU is128,
signaling MTU64. Malformed signaling is counted and discarded. Configuration
continuation and non-Basic modes are rejected. Excess ACL credit, invalid H4
indicator/oversized frame or internally exhausted response queue is terminal:
one diagnostic Hardware Error is forced after any output already in progress,
even if Event Mask disables ordinary Hardware Error events;
only independent reset recovers lost framing. Report queue admission is
nonterminal and atomic. No partial packets or key states are silently dropped.

The status getter exposes aggregate counts and state flags only, with an
explicit synthetic-v1 label. Logging and replay are rejected, and the opt-in
backend blocks migration/snapshots because session state is not serialized.
Use only synthetic fixtures in tests and receipts. Do not feed real private
input, addresses, pairing material or environment values. Raw fixture bytes
and the all-zero public session placeholder are not real secrets.

## Validation record

The [native record](validation/bt-keyboard-native-20261227.json) binds source
`dca1950a3c41273d4898053a7a6db858280b9db0` to both strict C11/O2/Wall/Wextra/
Werror/pedantic/static builds and 18 passing groups in ordinary and NDEBUG modes:
14,401 explicit runtime guards per mode, with a 9,872-byte host fixture context.
That size is not firmware RAM usage. The original launch, compiler and test
oracle failures are retained. The old source separately reproduced all five
official-contract mismatches in both modes before focused corrections.

Independent `tests/unit/test-bt-test.c` covers H4 segmentation, command-map and
discovery wire layouts, association positives/negatives, Boot ordering/framing,
usages, signaling MTU/rejections, Basic configuration, HCI fragmentation and
both credit directions, queue bounds, reset/isolation, disconnect/event masking,
current-state GET_REPORT without consuming queued input, and ignored unsupported
HID_CONTROL. The partial-ACK/disconnect/reconnect control passed without a model
change. Full QEMU candidate/chardev and ESP32/C3/S3 regressions are separately
owned by QEMU main; this native record establishes no guest, firmware-adapter,
physical keyboard, radio or cryptographic result. Installed/consumer runtimes
were not changed by this work.
