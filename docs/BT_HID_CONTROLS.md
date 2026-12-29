# Opt-in generic HID controls fixture

`-chardev bt-test,id=bt,profile=ble-hid-controls` selects a public synthetic
Report-only HID peer. The default Classic keyboard and the existing mouse,
sensor, data and BLE keyboard profiles retain their contracts. This fixture
does not claim Boot keyboard support, radio, SMP, cipher interoperability or
general device qualification. The public address ends in fixture index6 and
its advertised Appearance is generic HID, rather than a Boot keyboard claim.

| Report ID/type | Descriptor-defined value | Value/CCCD/Reference handles |
| --- | --- | --- |
| 1 Input | Modifier, reserved, six keyboard usages:8 bytes | 25/26/27 |
| 1 Output | Five LED bits and constant padding:1 byte | 29/none/30 |
| 2 Input | One Consumer-page selector, little-endian16,0..0x03ff | 32/33/34 |
| 3 Input | System Power Down/Sleep/Wake Up bits0/1/2 and five constant bits | 36/37/38 |

Each input report has its own CCCD. Report IDs are carried by Report Reference
metadata and are absent from GATT values. Report Map is handle21, read in
bounded fragments at ATT MTU23. Its immutable long value is borrowed directly
from the static descriptor, not copied into the old80-byte attribute buffer.
There is no Protocol Mode or Boot Input/Output characteristic. Applications
must discover the map/references and derive formats, not assume these handles.

QOM controls are typed public fixture inputs:

- `x-synthetic-keys`: existing seven hexadecimal octets, modifier then six usages.
- `x-synthetic-consumer`: exactly two hexadecimal octets in little-endian order;
  `e9 00` is Consumer Volume Increment, `00 00` releases the selector.
- `x-synthetic-system`: exactly one hexadecimal mask octet; `01`, `02`, `04`
  select the declared System bits and `00` releases them. Bits3..7 are rejected.

Injection requires this profile, the existing secure fixture session,
encryption/authentication, an enabled matching CCCD, active HID state and queue
space. Invalid input and queue exhaustion do not publish a partial report or
change the held value. Disconnect and reset clear every held input and CCCD.
System usages are synthetic data for the diagnostic firmware display; this
backend never injects host OS keys or invokes host power operations.

The existing public SC store/controller vector and established QEMU entropy
provider are unchanged. A pre-provisioned store witness is host-admission
evidence, not proof of first pairing or real link-layer cryptography.

Normative references: [HOGP1.0 sections4.6.1.2,4.8,4.8.1](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/HOGP_v1.0/out/en/index-en.html)
for discovery, subscriptions and Report-ID translation; [USB-IF HUT1.7](https://www.usb.org/sites/default/files/hut1_7.pdf) for Consumer and System
usage definitions. These are implementation references, not a qualification.

Native and UART/QMP tests, a separate candidate provider build, existing-profile
regressions and a genuine current-firmware NimBLE-to-LCD guest are distinct
gates. Source preparation alone does not pass any of them. The old minimal
NimBLE guest adapter cannot be relabelled as a current standalone LCD test.
Installed and consumer-pinned runtimes remain unchanged.

## Collected qualification

The [source-bound qualification](validation/consumer-system-hid-20261229.json)
passes nineteen native/syntax stages, the two-system Windows provider build,
all fifty-four model/profile compatibility selections, and the genuine current
NimBLE-to-LCD guest. The unchanged firmware image passes its separate corrected
metadata qualification without a rebuild.

The guest verifies twelve Consumer and three System press/release pairs, an
existing keyboard press/release, held-input disconnect cleanup, and a fresh
store-backed reconnect with cleared state and another press/release. All
thirty-eight snapshots match their declared text rows; independent collection
rechecks the raw pixels and input/product identities. Guest/controller/owner
exit zero with actual console EOF, reader join and natural process closure.

Two earlier oracle negatives remain recorded: missing parenthesis glyphs in
the Python comparator and an expected keyboard label missing its production
US-layout suffix. Only host expectations changed; the model and firmware were
not rebuilt. A pure preflight now binds the real font/formatter and covers all
forty-two expected labels and thirty-eight characters. This result remains an
external-HCI diagnostic qualification; first-pair SMP, RF/cipher, internal
controller and physical acceptance stay outside its scope.

## Transport modes and the same-image goal

The external HCI/H4 connection on the emulated ESP32 UART2 remains an explicit
diagnostic option. UART0 is the management console; an unused UART1 slot keeps
the Bluetooth backend attached to UART2. This does not create a host COM port.
The current fixture must be selected with `-chardev bt-test,...`; it is not an
automatically enabled radio or a model of the internal ESP32 controller.

The next hardware-model goal is one unchanged Hardware firmware image running
on both the board and QEMU through the internal controller and the SDK's VHCI
callbacks. Acceptance requires actual controller initialization, register and
interrupt behavior, and end-to-end host/input evidence. The current UART test
does not establish that compatibility.

After the internal-controller path is implemented and qualified, it becomes
the normal path. Retain the UART diagnostic as an opt-in mode, disabled by
default, with no automatic fallback when internal-controller initialization
fails. Preserve existing profile selection and installed consumer runtimes.
