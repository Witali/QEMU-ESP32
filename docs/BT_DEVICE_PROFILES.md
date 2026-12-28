# Synthetic Bluetooth device profiles

This follow-on starts at qualified main
`ffa22d8a24c6980471614dc76431cd8cf0d0e7a9`. It extends the opt-in `bt-test`
diagnostic endpoint with an explicit device registry. The default remains the
[synthetic-v1 Classic keyboard](BT_KEYBOARD_TEST.md). UART0, legacy ASCII input,
chip models, physical VHCI and installed or consumer-pinned executables keep
their existing contracts. The separately owned UART2 firmware adapter initially
targets that stable keyboard contract; it does not acquire LE support here.

| Profile | Bearer | First implemented operations |
| --- | --- | --- |
| `keyboard` (default) | Classic Basic L2CAP/HIDP | Existing Boot ID1 keyboard, association scenarios and admission checks |
| `mouse` | Classic Basic L2CAP/HIDP | Boot ID2, three buttons, relative X/Y, current buttons GET_REPORT |
| `ble-sensor` | LE fixed ATT CID4 | Battery Level read/notify and Temperature read |
| `ble-data` | LE fixed ATT CID4 | Custom service: up to 20 bytes, read/write/write-command/notify loopback |

These are finite synthetic peer fixtures for testing host code, not a complete
Bluetooth controller or a Bluetooth qualification claim. There is one link per
backend. Multiple backend instances have independent profiles, queues and reset.
No host radio, keyboard capture, network, serial device, timer or random source
is opened. Audio, RFCOMM/SPP, BLE HID, gamepad descriptors, SDP, SMP, encryption,
privacy, signed writes, bonding, EATT, LE credit-based channels, indications and
long/reliable writes are outside this first profile foundation. A custom GATT
data service is not advertised as the Serial Port Profile.

## Profile and transport lifecycle

Select a profile explicitly on the optional backend; omitting `profile` preserves
the keyboard default and the existing `data:{}` QMP creation form:

```text
-serial stdio -serial null -chardev bt-test,id=bt,profile=ble-sensor -serial chardev:bt -monitor none
```

The new optional string belongs only to `bt-test` configuration; the shared
chardev option table gains its string declaration. Other backend parsers and
all UART/machine code are unchanged. QMP creation uses the standard form:

```json
{"execute":"chardev-add","arguments":{"id":"fixture","backend":{"type":"bt-test","data":{"profile":"ble-data"}}}}
```

Use `qom-get` on `/chardevs/bt` for `x-synthetic-profile` and
`x-synthetic-capabilities`. `x-synthetic-profile` is also writable when the
selection conditions below hold. The existing status fields remain aggregate
only; its label stays `synthetic-v1` for keyboard and is `synthetic-v2` for other
profiles. Existing keyboard/scenario/reset/disconnect properties retain their
names. Additional write-only properties accept synthetic fixtures:

| Property | Example value | Meaning |
| --- | --- | --- |
| `x-synthetic-mouse` | `"05 81 7f"` | Buttons 5, X=-127, Y=127; three hexadecimal bytes |
| `x-synthetic-sensor` | `"73 -1234"` | Battery 73%, temperature -12.34 Celsius; decimal integers |
| `x-synthetic-data` | `"01 02 03"` | Three data bytes; 0..20 space-separated hexadecimal bytes |

For data, an empty string sets an empty value. Sensor temperature -32768 means
unknown. Injection into the wrong profile, malformed/out-of-range values or
insufficient notification queue space returns a generic error without echoing
input. Sensor/data injection can set a disconnected fixture; HCI/system/reset
then restores defaults, so inject after reset when preserving a value matters.
No payload getter, log or environment capture is introduced. Use synthetic
test values only. Backend logging, replay and migration remain blocked.

The pure-C registry supplies the profile name, bearer, fixed public peer identity
and capability text. Adding a class requires its own registry entry, bounded
state, wire implementation and independent tests; a Class of Device number alone
does not implement a profile. The common H4 parser, one command credit, one
128-byte controller ACL credit, host fragmentation/credits, 16-slot event/ACL
queues and terminal framing-error policy are shared. Profile selection requires
a disconnected, nonfaulted, drained transport with no partial packet or pending
credits and no active scan. Selecting a different profile resets the fixture and
scenario to `confirm`; it cannot replace a live GATT database or HID device.

Independent reset preserves the selected profile and aggregate counters and
restores deterministic values: battery 100%, temperature 2000 (20.00 Celsius),
empty data, zero buttons, no CCCD subscription, scan disabled and default masks.
Disconnect clears session/channels/subscription but preserves sensor/data
values. HCI Reset finishes any H4 packet already in progress as before. An
independent transport reset still requires the producer-stop/UART-FIFO/parser
flush coordination documented for synthetic-v1. No hot chardev-only recovery
capability is inferred for an uncoordinated firmware adapter.

Classic profiles preserve the explicit synthetic security scenarios, including
negative admission cases. Their authentication/encryption events are fixtures,
not cryptographic operations. LE profiles expose deliberately public,
unencrypted values only: their supported-command/feature maps advertise no
cryptography and their link flags remain unauthenticated and unencrypted.
Classic authentication commands and LE encryption commands are unsupported on
LE profiles. There is no replacement for physical security or vendor controller
initialization. Only `confirm` and `reject-connection` scenarios apply to LE.

## Classic Boot mouse

The control PSM0x11 must be configured, then the positive SET_PROTOCOL(Boot)
handshake fully delivered, before interrupt PSM0x13 is admitted. Mouse input is
HIDP `a1`, Report ID2, button bits0..2, signed relative X, signed relative Y.
Each axis is -127..127; buttons are0..7. A zero report releases buttons without
motion. Keyboard injection is rejected on mouse and vice versa. No wheel or
Report Protocol descriptor is provided. The mouse uses peripheral Class of
Device minor0x80, while the keyboard retains minor0x40 and its exact identity.
GET_REPORT ID2 returns current buttons with zero relative deltas, without
consuming queued movement; accepted movement is an event, not a held position.
Queue-full or invalid injection rejects atomically without changing buttons.

## LE discovery and connection subset

The local HCI endpoint models a Central and one fixed public peripheral. The
peer addresses are public test constants defined in the registry, not observed
device identities. LE Set Scan Parameters accepts public addressing and no
filter list; legacy passive/active scan is finite. Each successful scan-enable
command produces one deterministic ADV_IND observation, subject to both the
global LE Meta mask and LE subevent mask. There is no periodic advertising or
radio timing. Advertising uses Flags, the actual service UUID list and a
complete fixed name, within31 bytes. No scan response is needed for the fixture.
Reset defaults permit passive scanning immediately: interval/window0x0010 and
public own addressing. Disabling scanning ignores Filter_Duplicates, including
reserved values in that ignored field, as required by Core7.8.11.

LE Create Connection validates scan/interval/latency/timeout fields, public
addressing and the single-link boundary. Success emits Command Status followed
by LE Connection Complete. A missing fixture peer or reject-connection scenario
produces failure0x3e, not a fabricated live link. Read Remote Features reports
the same zero LE feature set as Read Local LE Features. Version data explicitly
uses a local fixture revision and unassigned manufacturer placeholder; it is
not a vendor controller identity. Unsupported operations return Unknown HCI
Command. There is no real connection scheduling or pending radio procedure.

Host-to-controller LE ACL uses PB0 for the first fragment and PB1 for continuation;
Classic keeps its previous PB0/PB2 first-fragment handling. Controller-to-host
traffic uses PB2/PB1 and common host-buffer limits. ACL completion events remain
independent of host output credits. Host Number Of Completed Packets keeps its
silent no-command-credit success exception, including zero handles and no-link
ignore behavior. Unimplemented fixed CIDs are counted/discarded; no SMP payload
is interpreted or accepted as successful security.

## Fixed GATT databases and ATT behavior

Both LE profiles include GAP0x1800 (Device Name, unknown Appearance0) and
GATT0x1801 (Server Supported Features0). Definitions are fixed while the profile
is selected. Service Changed, Client Supported Features, Database Hash and
robust caching are not exposed. The optional server feature value advertises
no EATT. All values and descriptors are public and readable without security.

| Handles | Common/fixture attributes |
| --- | --- |
| 1..5 | GAP service, Device Name declaration/value, Appearance declaration/value |
| 6..8 | GATT service, Server Supported Features declaration/value |
| 9..12, sensor | Battery service0x180f, Battery Level0x2a19 declaration/value, CCCD0x2902 |
| 13..15, sensor | Environmental Sensing0x181a, Temperature0x2a6e declaration/value |
| 9..12, data | Custom128-bit service, custom characteristic declaration/value, CCCD |

Data service UUID is `7e57b100-7a2d-4f3a-9b16-544553540001`; value UUID ends
`0002`. They are test identifiers, with no SIG assignment or external provider
contract. Data value properties are Read, Write Without Response, Write and
Notify. Guest writes update a bounded0..20-byte value; when subscribed, a
deterministic echo notification follows the Write Response. Write Command has
no response. Queue admission reserves response/notification space before value
mutation. Unprocessable commands are discarded and counted, as ATT commands
are unreliable; they never generate an ATT error or fabricate acceptance.

Battery is0..100, read-only for the guest, with notification only on change when
subscribed. Temperature is read-only signed16,0.01 Celsius, -27315..32767;
-32768 encodes unknown. Temperature notification is not exposed. CCCD is exactly
two bytes, per-link, default0; only0 (disabled) and1 (notify) are accepted.
Indication/reserved bits are rejected. No bonded persistence is implemented.

ATT MTU is23. Exchange MTU returns23 for a valid client MTU>=23. Supported
requests are Find Information, Find By Type Value, Read By Type, Read By Group
Type (primary/secondary services), Read, Read Blob and Write. Discovery stops
at MTU or UUID/element-size transitions and accepts Bluetooth-base128 encodings
of16-bit types. Invalid handles, reversed ranges, malformed PDUs, unavailable
attributes, invalid offsets, unsupported grouping, writes to read-only values
and invalid CCCD length/value have distinct standard errors. Unsupported
requests get Request Not Supported. Responses and signed/unknown commands are
discarded; there is no signature computation or verification.

## Official sources and verification boundary

Normative layouts reviewed on27 December2026; source references are factual
wire/API requirements, with no copied specification tables or descriptors.

- [Core v6.0 Vol4 PartE §§5.4,6.27,7.3,7.4,7.7.65,7.8](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host-controller-interface/host-controller-interface-functional-specification.html): HCI maps, masks, credits, LE commands and event fields.
- [Core Vol3 PartF §§3.3–3.4](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host/attribute-protocol--att-.html): ATT MTU, discovery, reads/writes, errors and command no-response semantics.
- [Core Vol3 PartG §§2.5,3.3.3.3,7](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host/generic-attribute-profile--gatt-.html): UUID equivalence, CCCD and fixed-database service characteristics.
- [HID1.1.2 §§3.1.2.3,3.3,5.1.14](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/hid_v1-1-2_1761240898/HID_v1.1.2/out/en/index-en.html) and [USB HID1.11 AppendixB.2](https://www.usb.org/sites/default/files/hid1_11.pdf): Boot order/IDs and three-byte mouse fields.
- [Assigned Numbers](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Assigned_Numbers/out/en/index-en.html), [Battery Service1.1 §3.1](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/BAS_v1.1/out/en/index-en.html) and [GATT Specification Supplement §3.235](https://btprodspecificationrefs.blob.core.windows.net/gatt-specification-supplement/GATT_Specification_Supplement.pdf): service/type identifiers, Battery Level and Temperature encodings. This fixture makes no full Environmental Sensing Profile/service-conformance claim.
- [QEMU chardev/serial invocation](https://www.qemu.org/docs/master/system/invocation.html) and [QMP/QOM](https://www.qemu.org/docs/master/interop/qemu-qmp-ref.html): explicit opt-in and control. This tree's `qapi/char.json`, `chardev/char.c`, `include/chardev/char.h` and QOM property APIs determine the local implementation.

The [native evidence record](validation/bt-device-profiles-native-20261227.json)
binds implementation `642099902c74e8847261b297934a675ce8bb3615` to four strict
C11/O2/Wall/Wextra/Werror/pedantic/static builds and passing ordinary/NDEBUG
suites: unchanged keyboard 18 groups/14,401 guards and profiles 15 groups/5,545
guards per mode. The 9,912-byte context is host fixture storage, not firmware RAM.
[local run identity omitted] separately reproduced both official scan mismatches in each mode
before correction; [local run identity omitted] was withdrawn before any execution. All executed
owners closed naturally at Job0 with unchanged inputs. No negative was erased.

`test-bt-profiles` supplies independent wire transcripts for the registry,
mouse, LE masks/connection negatives, both GATT databases, errors, subscription,
queue atomicity, fragmented credits and reset/isolation. QAPI generation passed
and the offline two-target candidate compiled and linked successfully. The
[full qualification record](validation/bt-device-profiles-qualification-20261227.json)
binds all five products to that same implementation and 69 passing functional
invocations:

| Collected selection | Result |
| --- | --- |
| QEMU-linked units and real UART2/QMP controllers | 18 keyboard/15 profile unit groups; unchanged keyboard 90 packets/23 queued reports; mouse 36, sensor 29 and data 55 packets, including 26 admitted notifications |
| Supported-model/ISA/reset selection | All 46 cases pass, including ESP32, ESP32-C3 and ESP32-S3 |
| Clock, UART/default-off-on/tail, ASCII, compatibility, SPI, SD and modular | All 9 controllers pass |
| I2S/DAC timeline, panel, PCF and network | All 10 controllers pass; panel includes 4 rejection and 12 positive rotation/mode outcomes |

The first AF_UNIX socket failure was reproduced as WinSock 10013 inside the
sandbox; all four short/long and native/forward-slash host controls passed
outside it. Fresh Smoke02 then passed unchanged model assertions. IO01 was
never run after a stale output/report path was found. IO02 preserved four audio
positives and the complete panel transcript, then stopped at an erroneous JSON
report declaration: the panel helper writes stdout only. IO03 ran only the five
remaining controllers. The worker's strict report-existence check was retained
for helpers that actually write reports. No model correction or rebuild was
needed for these launch/declaration findings; all original evidence is retained.

All executed owners collected natural Job0 and unchanged frozen inputs. All 28
installed runtime files, both complete old-runtime snapshots, the pinned FIFO
binary and clean C3 source remain unchanged. Candidate products stay in ignored
task outputs. This establishes synthetic QEMU behavior, not SDK guest, physical
keyboard, radio or cryptographic interoperability. The topic is not merged or
published by this qualification, and no installed runtime is replaced.

The separate [ESP-IDF example audit and test plan](BT_ESP_IDF_EXAMPLE_TESTS.md)
pins the installed official HID-host example and identifies its genuine SDK
transport/profile prerequisites. Those examples are compatibility targets;
they are not silently counted as executed by these native or QEMU wire suites.
