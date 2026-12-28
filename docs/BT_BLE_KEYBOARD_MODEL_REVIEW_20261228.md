# Qualified Bluetooth keyboard model and guest route

The qualified QEMU candidate provides a synthetic BLE HIDS keyboard over HCI
UART H4. The guest runs genuine NimBLE, SDK HOGP discovery, the production
report-map decoder and input latch. Nine restored-store host cases pass.
First pairing, radio and packet cryptography are outside this fixture.
Full-game keyboard movement remains a separate unaccepted test.

## Source boundary

Implementation authority is `5bbe63e7b576296ce420e7f15223beaab8ed19fb`, retained
by baseline evidence tip `99433f487f51acf94c5b86b36ad443d5ba2760e5` on
`codex/ble-keyboard-qemu`. The later game lane uses the same model bytes.
Build07 products are an isolated candidate; installed and consumer-pinned
QEMU remain unchanged. This review reads existing source and collected
results; it does not rerun suites, modify the model or promote a runtime.

Paths below refer to that exact implementation, not whichever executable is
found first on a host PATH.

| QEMU source | Role |
| --- | --- |
| `chardev/char-bt-test.c` | Opt-in `bt-test` chardev, frontend backpressure, QOM report injection, numeric status and entropy adapter |
| `chardev/bt-test.c` | H4 commands/ACL, command and host-buffer credits, L2CAP routing, queues, reset and disconnect |
| `chardev/bt-test-le.c` | Declared LE command/event subset, advertising/connect, public restored-key fixture and ATT dispatch |
| `chardev/bt-test-hids.c` | Fixed HID/Battery/DeviceInfo server, report map, operational permissions, CCCDs and keyboard notifications |
| `chardev/bt-test-profile.c` | Explicit profile/capability table; Classic defaults and older profiles remain separate |
| `include/chardev/bt-test.h`, `bt-test-internal.h` | Local model API, per-instance state and entropy interface |
| `qapi/char.json` | Chardev backend option definitions |

## How a key reaches the game

```mermaid
flowchart LR
    A[Reviewed QMP key report] --> B[bt-test HIDS notification]
    B --> C[ATT / L2CAP / HCI ACL]
    C --> D[ESP32 UART2 H4]
    D --> E[Real NimBLE and SDK HOGP]
    E --> F[Production report-map decoder]
    F --> G[Keyboard latch]
    G --> H[Application input merge]
```

The ordinary-ROM/raw-MTD guest attaches `profile=ble-keyboard` to UART2.
Its controller-disabled NimBLE uses the real H4 transport. The chardev opens
no host radio, physical keyboard or Bluetooth socket. UART0 is an owned
console/management channel; its `@BT` commands select and connect a peer.
They do not inject game keys. Full-game input uses HIDS notifications through
UART2, rather than UART ASCII, QMP display keys or direct application calls.

The model has 37 fixed ATT handles for HID, Battery and Device Information,
an ATT MTU of 23 and a 66-byte report map. Its keyboard report has an
eight-bit modifier, a reserved byte and six usage slots. Report ID1 is
described by the map/reference; the GATT report value is eight bytes without
an extra ID prefix. The model also implements separate Report/Boot CCCDs,
protocol mode, LED output and suspend/control state. Notifications require
the linked, admitted, subscribed and unsuspended model state and queue space.

The production host side remains generic. At firmware ancestor
`fdf1de5e394df60f8323868c817f115116d3748c`:

- `components/pm_bt_keyboard/controller/pm_ble_game.c` handles real SDK open
  and input events: `kb_add_map`, then `kb_input` and `kb_latch_update`.
- `components/pm_bt_keyboard/protocol/keyboard_report.c` interprets the
  received report map; it does not identify keyboards through a name or
  VID/PID whitelist.
- `components/pm_bt_keyboard/protocol/keyboard_latch.c` and
  `pm_ble_game_take` retain/consume decoded input.
- `tools/prepare_ble_hid.py` and `tools/ble_hid_lifecycle.c` generate the
  source-bound SDK HID port with actual MTU/open/security/discovery lifecycle
  completion and retirement.

`tests/guest/ble-keyboard/prepare.py` exports those real sources and SDK HID
files with an exact reversible external-controller startup seam. The minimal
driver uses standard store APIs on disposable images. Full-game exports add
the real 16-entry, generation-bound PMBT menu path and actual game merge.
The old four-entry peer projection is safe only for its declared one-peer
minimal fixture and is not a multi-device API.

## Security semantics

HCI Start Encryption validates an explicit public restored-bond test vector.
A match updates synthetic link state and emits the relevant controller event.
It does not encrypt packets or prove SC, MITM or key provenance. The model's
internal authenticated flag is consequently not equivalent to a successful
real pairing ceremony.

The actual guest still performs standard store lookup and applies its real
Strict/Compatible predicate to encrypted/bonded/key-size/authentication
metadata. Compatible's auth0/key16 positive and Strict's corresponding denial
are both exercised with the genuine host. The diagnostic seed neither writes
a fabricated connection descriptor nor bypasses the admission predicate.

Missing keys cannot trigger real pairing in this fixture: its SMP route returns
Pairing Failed / Not Supported. LE Rand uses `qcrypto_random_bytes`, with an
explicit failure path instead of a successful constant fallback. This supplies
host startup entropy but does not implement an SMP exchange or cipher.
No real bond material, address or secret needs to be extracted from a device.

## Completed meaningful tests

The [canonical baseline](BT_BLE_KEYBOARD_QUALIFICATION_RESULT_20261227.md)
records 71 accepted model/peripheral selections across 72 attempts, preserving
an earlier test-cleanup negative. Coverage includes ESP32/C3/S3 and the older
Classic/LE profiles; the final native suites have 18/15/10 groups in both
ordinary and NDEBUG modes. The corrected HIDS-only follow-up includes all
three declared wire subcases.

Nine ordinary-ROM real-NimBLE fresh-store cases in five collected stdio
capsules establish the following bounded host behavior:

| Policy / fixture | Actual outcome |
| --- | --- |
| Strict matching | Input, remote held/modifier clearing, normal reset, exact store restore, rescan/reconnect, release and local disconnect |
| Compatible matching | The same full matching lifecycle |
| Compatible auth0/key16 | Initial secure admission and decoded input |
| Strict missing, wrong, auth0, inconsistent SC15 | Four input/held-state denials |
| Compatible missing, wrong | Two input/held-state denials |

All nine cases have actual child0, pipe EOF, joined reader, unchanged input/SDK
inventories and natural Job0. The SC15 record is deliberately inconsistent
negative metadata; it is not a valid shorter legacy-key positive. Earlier TCP
reset/EOF collection negatives remain preserved, rather than being relabeled.

Source-bound corrections already exercised include standard remote-version
completion required by NimBLE, ATT discovery/permission behavior and
controller-to-host flow setup ordering. The old H4 assertion was observed with
all 24 ACL buffers exhausted. The corrected HIDS flow path accepts enable
before Host Buffer Size, holds ACL until buffers are described, preserves
pending credits on rejected resize and releases fragments through silent Host
Completed commands. Fresh genuine-host input/lifecycle cases then pass. No
vendor assertion removal, security weakening or pool enlargement was used.

## Limits and concrete next work

- No RF/PHY/channel/interference/coexistence or physical timing model; RSSI
  and the single public advertiser are fixtures. A virtual-air/multi-peer layer
  is not implemented or qualified.
- No initial SMP/SC/legacy key exchange, packet-cipher verification or real
  pairing interoperability. Restored public-key admission is the tested scope.
- No general controller-specification conformance, DLE or LE credit-based
  channels. Advertised capabilities describe the narrow implemented subset.
- No qualified RPA/privacy resolution or valid legacy7..15 guest-positive
  matrix. Native policy exercises do not supply that missing guest evidence.
- Fixed handles/map/report shape are one HIDS server fixture, not an emulator
  of every possible keyboard. The genuine host decoder is a separate generic
  implementation.
- Active backend migration/snapshot/replay and generic raw chardev logfile
  use are blocked rather than silently accepted.

No new emulator defect is established by the current full-game failure.
Original reaches the real secure menu and engine loading, then fails a
28,800-byte production shot allocation. Compact16 now has independently
collected target compilation/ABI evidence for a 25,600-byte payload, with
unchanged sound/security/resources and 400 shots. Actual allocation and
keyboard-driven gameplay remain unaccepted: the actual Compact16 measurement
still fails the genuine 25,600-byte shot allocation. The first host Full compile fails
on an omitted `pm_star_view_frames.inc`. The corrected fixture compiles and
executes 5,434 Original updates before its legacy cold-read fault expectation
fails: mapped views survive the chosen capacity mutation. A precisely labeled
bounded-reader/mapped-view witness is being prepared with full state/pixel/PCM
checks retained. Its corrected six-arm Full comparison is now independently
positive, with complete direct-star/legacy request accounting. Neither earlier
failure establishes a QEMU model defect. The
[game result](BT_BLE_FULL_GAME_RESULT_20261228.md) records these stages.

Repair acceptance requires the collected current production comparison and a
target guest that starts Play via HIDS, observes real ship movement and release.
The owner's one diagnostic sequencing exception produced the separate target
allocation negative; it never grants final repair acceptance. The immediate
next case must measure genuine failed-allocation heap context, with no blind
replay or memory inflation. An intro/menu transition alone is insufficient. Shared four-guest admission
permits independent reviewed cases; it does not waive these gates or justify
an unchanged baseline rerun.

One documentation-only inconsistency remains: the `@profile` comment in
`qapi/char.json` omits `ble-keyboard`, while the actual string parser/profile
table supports it. This review records the stale description without changing
the frozen implementation. The separately proved SDK stale-header allocation
classification issue is also distinct from these guest/model results and is
not silently imported as a vendor patch.

This source/status review authorizes no implementation merge, runtime
replacement, physical action or external publication.
