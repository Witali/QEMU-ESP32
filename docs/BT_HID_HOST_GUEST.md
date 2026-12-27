# Official HID host compatibility work

**Paused, incomplete:** [the collected native checkpoint](BT_HID_HOST_RESUME.md)
preserves two independently demonstrated Boot-advertisement/command defects.
They remain unresolved in this candidate; no SDK image or guest has run.

Work is isolated on `codex/esp-hid-host-qemu`, dependency base
`d6ba7293aaf068bcefbc821200d52b88f5c09290` from the retained qualified profile
topic. It is not a main integration or installed runtime update. Native, SDK
and guest results for this scope must be collected separately; source below
is a candidate, not a passed SDK compatibility claim.

The [guest source and adaptation exporter](../tests/guest/esp_hid_host/README.md)
use the real ESP-IDF host-only HCI API. The exporter validates upstream file
hashes, retains originals/notices, and creates fresh task-local copies. Its
Classic configuration explicitly disables Espressif coexistence vendor
commands. The adapted main retains `esp_hidh_init`, scan, open, the SDK SDP
client and report parser; raw example logs are replaced with aggregate
receipts. Only the fixed synthetic identity is selected. Numeric confirmation
requires an explicit runner `c <attempt>` or `r <attempt>` line on UART0 after the pending receipt;
legacy PIN is rejected. Neither vendor init stubs nor fabricated SDK callbacks
are used. The old MiniBoot transport/physical firmware remain separately owned.

## Classic diagnostic fixture

`profile=classic-hid` adds a separately selected SDP/Report keyboard, public
synthetic peer `02:00:00:00:00:05`. The default `keyboard`, `mouse`, public LE
sensor and public LE data fixtures retain their existing admission rules.

The new profile alone accepts public Basic L2CAP PSM1, local CID0x42. HID PSMs
0x11/0x13 still require the diagnostic authenticated/encrypted state. In Report
Protocol the new fixture allows interrupt after configured control; existing
Boot-only fixtures still require the completed Boot acknowledgment first.
Keyboard input uses HIDP DATA(Input), Report ID1 and eight USB bytes. Both
current input GET_REPORT and bounded five-bit LED output are implemented.

SDP supports Service Search, Service Attribute and Service Search Attribute.
Requests are at most128 bytes, patterns at most12 UUIDs, sorted attribute
filters at most12 ranges. UUID16/32/base-UUID128 matching and network byte order
are explicit. Responses are bounded by negotiated peer MTU and128 bytes,
with a1024-byte assembled attribute result. Continuation tokens contain only
an opaque sequence and offset, are bound to the retained request/operation,
and are cleared on SDP close, link disconnect and reset. Lengths, invalid
handles, malformed data elements and invalid continuation states produce
specific SDP errors; no host address or internal pointer is exposed.

The static HID record includes the mandatory HID1.1.2 attributes, control and
interrupt protocol descriptors, language/profile metadata and a single ID1
keyboard report descriptor. A separate Device ID record uses an explicitly
unassigned diagnostic vendor placeholder; it makes no commercial assignment
or product conformance claim. Virtual cable, persistent reconnect, radio
timing and genuine pairing are outside this fixture.

The independent wire tests exercise public SDP versus protected HID,48-byte
MTU continuation across multiple requests, assembled descriptor bounds,
transaction IDs, stale continuation rejection, malformed sizes/handles,
Report Protocol input/current-state retrieval/LEDs and reset/disconnect.
Existing keyboard/profile suites remain required alongside the new suite.

## Normative sources

Behavior is bound to [Core6.0 Vol3 PartB sections3–4](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host/service-discovery-protocol--sdp--specification.html),
[HID1.1.2 sections3 and5.3/Table5.3](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/hid_v1-1-2_1761240898/HID_v1.1.2/out/en/index-en.html),
the [official ESP-IDF HID host example](https://github.com/espressif/esp-idf/tree/v6.1.1/examples/bluetooth/esp_hid_host)
and its pinned installed source. BLE HIDS and its encrypted-admission fixture
are a distinct next source/validation stage, governed by
[HOGP](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/HOGP_v1.0/out/en/index-en.html)
and the [HID Service](https://www.bluetooth.com/specifications/specs/human-interface-device-service-1-0/).
Synthetic security events prove only host admission behavior; no SMP,
cryptographic, link-layer encryption or physical interoperability result
follows from them. Installed and consumer-pinned QEMU are unchanged.
