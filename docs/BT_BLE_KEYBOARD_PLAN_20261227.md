# BLE keyboard implementation and qualification plan

Status: **resumed for BLE only** by a new explicit human implementation/test
request. The original plan-only checkpoint is `7379bd043e50f38684e7cb533dc35c1fd8405e3d`.
Implement and test an opt-in virtual BLE keyboard, including an actual ordinary
ROM/MTD firmware guest, while preserving installed/consumer QEMU. New jobs need
their own finite source/pin/argv and resource assessment. This scope excludes
unrelated Classic SDP, ESP8266, RAM/ASM and game-performance work.
PowerManga main retains all physical/COM ownership. No push is requested.

## Resumed execution and ownership

The created isolated branch is `codex/ble-keyboard-qemu` at exact qualified
profile dependency `d6ba7293aaf068bcefbc821200d52b88f5c09290`, worktree
`.worktree/ble-keyboard-qemu`. It excludes the unresolved Classic SDP changes.
The dedicated QEMU model lane owns implementation and is the sole test/build/
guest launcher. QEMU main owns independent contract/evidence review, catalog
and final result. The PowerManga owner supplies the actual firmware/NimBLE
transport seam and resource compatibility. No duplicated workload.

- [x] Read live instructions/catalog, qualified profile source and paused
  checkpoints; acknowledge new authorization and preserve unrelated work.
- [x] Freeze actual current NimBLE/internal-controller versus named external
  UART2 H4 firmware configuration with its owner; record SDK/library/source pins.
- [x] Implement bounded opt-in HIDS and independent wire/security negatives,
  preserving the existing four profiles and unsupported/default paths.
- [x] Add and qualify standard HCI LE Rand for this profile using QEMU's
  established entropy API. The pinned SDK forces privacy on ESP32; a guest
  config flag cannot remove that startup dependency. Preserve real SDK
  defaults, error reporting and all old profiles' unsupported paths.
- [x] Collect strict native proof and a newly admitted candidate build.
- [x] Exercise actual UART2/QMP BLE keyboard behavior and meaningful existing
  ESP32/ESP32-C3/ESP32-S3/default/profile regressions on exact products.
- [ ] Collect a separately frozen actual firmware ordinary-ROM/MTD boot and
  input/disconnect/reset witness using the real host/library/application seam.
  A native trace, stopped qtest or manufactured initialization is insufficient.
- [ ] Verify source/product/evidence identities and protected runtimes, retain
  first negatives and actual closure, then commit the source-bound result.

## Actual capability and remaining gates

This checklist separates the minimal diagnostic guest from eventual game/menu
integration. Active, separately admitted jobs continue; this is not a new
execution grant or a claim that the entire chain already passes.

| Capability / gate | Actual checkpoint |
| --- | --- |
| HIDS source and native wire controls | Native11 passed at `5bbe63e7b5`: keyboard 18, profiles 15, HIDS 10 in both strict modes, plus actual QEMU/Windows-header syntax. Native10 retains four expected setup-order failures on the old model. Fresh provider/full regressions/firmware differential for this correction remain pending. |
| Standard LE Rand | Established QEMU entropy binding passed native framing/error/reset controls and compiled in Build04; actual guest use remains pending. |
| Windows QEMU provider | Build07 compiles all six products at `5bbe63e7b5`, with 15128 main-rehashed inputs and protected runtimes unchanged. Fresh runtime03 remains in progress, including a new HIDS cleanup-oracle correction. Previous Build06/runtime02's 71 passes remain bound to `ee17c37c9f`. |
| Genuine SDK configuration and transport | SDK06 compiled the real controller-disabled NimBLE/UART2 guest from repaired firmware `73f363fc77`, with actual Strict/security/privacy/UART/log-choice/compiler-definition guards. Main verified seven products, 70 critical pins and complete SDK inventory; producer full 50351 before/after pins are unchanged, natural Job 0. SDK03 and its old pending-open limitation remain historical evidence. |
| Ordinary-ROM/MTD boot and BLE discovery/select/connect | Guest06 on corrected Build07 and the unchanged SDK06 image reaches CONNECTED and genuine decoded input without the old H4 assertion. Its case remains negative solely for TCP reset/EOF collection after owned quit. Guest03/04/05 and Debug02 remain historical negatives. |
| Synthetic pre-provisioned security admission | Matching Strict fixture reaches encrypted/authenticated/bonded/keysize16 state. This does not qualify actual input, first pairing, cipher/RF, or the unrun missing/wrong/auth0/keysize15 guest negatives. Current Compatible source requires separate expectations. |
| First pairing and privacy | Model SMP/first pairing, RPA and identity resolution remain unsupported. LE Rand for SDK startup does not qualify those capabilities. |
| Input, release, reset, disconnect and backpressure | Guest06 observes five real decoded reports, held key/modifier and remote-disconnect clearing with no bad reports. Native and actual UART2/QMP controls remain separate. Genuine firmware reset/reconnect, store negatives and full case/pipe closure gates remain open. |
| Existing models and defaults | Final-product ESP32/ESP32-C3/ESP32-S3, old keyboard/profile and affected peripheral regressions passed in the 71-invocation selection. Main rehashed 65512 union inputs and verified installed/consumer protections unchanged. |
| Current game and full-screen menu | Separate later PowerManga integration; the minimal guest does not qualify the current game/menu or real keyboard/RF behavior. |
| Deterministic virtual-air layer | Newly authorized follow-on after current provider/SDK milestones and baseline guest; no source or runtime result yet. |

Subsequent source-bound connection preflight: Native08 reproduced unsupported
remote-version exchange; Native09 passes the focused HIDS-only correction at
`ee17c37c9f` (18/15/9 groups per mode). Build06 and its fresh 71-invocation
runtime02 selection now pass, including ESP32/C3/S3 and old profile/defaults.
SDK04's relative-path launcher negative is retained without a compiler result;
SDK05 compiled but failed the actual log-choice guard. SDK06 selects INFO via
its Kconfig choice and checks it before the application build, preserving all
other Strict source/policy bytes. Build06 and SDK06 have separate exact finite
admissions. SDK06 compiled with all guards positive, but Guest04 reaches only
CONNECT plus real-host encrypted/authenticated/bonded state for its public
Strict fixture, then asserts in H4 header reception before input. Guest05's
default `fast-rx=off` comparison reproduces that scoped outcome on identical
artifacts. Debug02 now establishes ACL allocation exhaustion at header
reception, with regular event pools available. The diagnostic case remains
negative because console EOF is false. Independent source review identifies
the SDK/model flow-setup order mismatch and a missing ACL-return callback
on early startup failure. Native10 reproduces the old rejection; Native11
passes the HIDS-only order/credit correction at `5bbe63e7b5`. A fresh
provider and genuine firmware differential are next.
No fast-receive defect, full causal chain, input or whole-guest PASS is claimed.
No installed-runtime change follows.

The firmware owner's later human-selected Compatible policy is a separate,
explicitly named source/configuration dependency, with Strict retained as an
option. SDK03 is immutable old-d44 Strict: its authenticated/encrypted/16-byte
admission expectations and negative controls remain unchanged. Consume and
review any later policy implementation separately; do not reinterpret old
Strict outcomes or alter the model to mask a firmware lifecycle defect.
The owner-reported lifecycle checkpoint `73f363fc77` also passed its physical
target gate. Its exact helper/header/generator and Strict diagnostic export
are reviewed for SDK05; QEMU guest qualification remains open. Later physical
key-distribution changes require a distinct immutable handoff.

That distinct handoff is now compiled as SDK07 from immutable `fdf1de5e39`,
with explicit Compatible configuration and its real host/security checks.
All seven products and effective policy/compiler definitions were verified;
full producer 50353 before/after inputs are unchanged, natural Job 0.
Its actual guest/input, auth0-keysize16 and missing/wrong-store controls
remain separate pending gates. Strict remains the default of the exporter.

## Follow-on: named deterministic virtual air

The human additionally requested implementation of a logical Bluetooth
environment after the current finite provider/SDK milestones. Keep their
frozen inputs unchanged and collect the baseline normal-ROM/MTD keyboard
witness before introducing this layer. It is opt-in and separately qualified;
existing fixture defaults and credits/reset/session ownership remain intact.

- Define bounded, named scenarios with multiple public synthetic devices,
  advertising/scan-response data, declared RSSI, appearance/disappearance,
  deterministic delays/drops and reconnect/timeout behavior.
- Preserve generic BLE/HOGP admission and Report Map/Report Reference driven
  IDs, types and lengths. Do not add physical-device name/VID/PID whitelists
  or device-specific fixed payload lengths. The existing synthetic ID1 map
  and standard Boot payload are fixture contracts, not general host length
  assumptions; later coverage should include varied report IDs/lengths.
- Bind scheduling and cancellation to explicit virtual/session state,
  bounded queues and reset. Preserve standard HCI semantics; a late firmware
  scan completion must not be replaced with an invented legacy HCI event.
- Exercise the firmware owner's current menu contract: more than 16
  advertisements against a 16-device cap, 8 entries per page, stable
  RSSI-descending order, ties/unknown RSSI, lost/late observations and stale
  index/generation rejection for UART LIST/SELECT/CONNECT.
- Freeze the exact later menu/firmware source with its owner, then collect
  independent native/wire controls and a source-bound ordinary-boot witness.
  The immutable `d44a6b4076` minimal guest is a separate baseline, not evidence
  for a newer full-screen menu.

The current `73f363fc77` minimal diagnostic is also explicitly single-peer.
Its full scan table can hold 16 entries, while the legacy `mb_host_t.peers`
projection has `MB_PEERS=4` and `peer_count` can exceed that projection.
Do not reuse its address-selection loop for multi-peer scenarios. The later
fixture must use a bounded full-table/generation API from a separate owner
handoff. This is a follow-on gate, not a reason to mutate the frozen one-peer
SDK06 or infer an existing physical menu defect.

This simulates logical advertising/link observations. It does not model
analog RF, antennas, interference/coexistence, channel physics, physical
latency or cryptographic interoperability. Keep real host admission and
established entropy unchanged; no fake production randomness or device access.

## Evidence and present capability

The firmware owner reports anonymized Windows parent-chain evidence for one
working Bluetooth keyboard using LE/HID-over-GATT service `0x1812`, without a
Classic HID `0x1124` service. No name, address, device identifier, bond or key
is needed in this plan. The original ESP32/CYD supports LE, but the current
physical MiniBoot source `95cec` is Classic-only. Its corrected Host Buffer
startup passed, and two Classic inquiries completed READY without peers or
protocol errors. These observations do not establish a radio or emulator fault.

Qualified QEMU implementation `642099902c74e8847261b297934a675ce8bb3615`
already has finite synthetic LE scan/connection events, fixed public peers,
ATT MTU23, a public Battery/Temperature fixture and custom data read/write/
notifications. These are the `ble-sensor` and `ble-data` profiles, not HIDS or
a complete LE controller. They do not implement HID Service discovery, a HID
Report Map, HID report/reference handling, SMP, bonding or real encryption.
The retained [69-invocation qualification](BT_DEVICE_PROFILES_QUALIFICATION_RESULT_20261227.md)
does not qualify a BLE keyboard or a firmware/SDK guest.

The paused official SDK lane, `codex/esp-hid-host-qemu` at
`556fefb4255a94ea4ff82ee5ec2644b816a10cae`, also has no implemented HIDS.
Its native baseline/expected-negative proof is retained; Classic SDP Boot
declaration/acceptance defects remain unresolved. A BLE roadmap does not
convert those results into an accepted SDK/controller release.

## Separate implementation stages

1. **Freeze the LE transport/discovery contract.** Review standard advertising,
   scanning, duplicate handling, event masks and connection HCI operations
   against the pinned SDK host requirements. Declare legacy/extended support
   accurately. Test public/random address types and distinguish advertised
   address from identity; unsupported privacy/resolution paths must remain
   explicit, without invented identities or successful unknown commands.
   Use public synthetic fixtures, never Windows device data or keys.
2. **Own bounded session state.** Define controller/host credits, H4 and ACL
   fragmentation/reassembly, queue admission/backpressure, scan cancellation,
   connection/disconnect and independent instance lifetime. Specify producer
   stop, backend reset, UART2 FIFO and host-parser flush ownership, then HCI
   reinitialization. Preserve current explicit unsupported paths/defaults.
3. **Add an opt-in HIDS fixture.** Implement ATT/GATT service and characteristic
   discovery for HID Service `0x1812`, HID Information, HID Control Point,
   bounded Report Map/long reads, Report characteristics and Report Reference
   descriptors, CCCD subscriptions and correctly framed input notifications.
   Bind report IDs/types/lengths to the descriptor; test press/release/modifiers,
   output reports, invalid handles/offsets/lengths, subscription clearing,
   disconnect and queue saturation. Advertise Protocol Mode/Boot characteristics
   only where implemented and tested; optional Boot capability must be truthful.
4. **Keep security admission explicit.** Preserve the SDK/firmware checks and
   established libraries. Public sensor/data behavior is not permission to
   downgrade HOGP security. Any synthetic pre-provisioned/controller security
   fixture requires its own public-data contract, positive/negative host
   admission and re-encryption checks, and unmistakable synthetic labeling.
   It proves no SMP, cryptographic, link-layer/radio or physical-latency result.
   No cryptographic research, vendor-private implementation, private Windows
   bond extraction or hardware security weakening belongs to this roadmap.
5. **Qualify two independent guest witnesses.** First bind eventual official
   `esp_hid_host` BLE discovery/GATT/report interoperability to exact SDK,
   configuration, source, transport, flash/ROM and QEMU hashes. Separately bind
   the current firmware's named diagnostic UART2/H4 adapter and ordinary
   ROM/MTD boot to its own frozen image/proposal. A stopped qtest or native
   transcript does not replace either guest. Keep vendor/hardware transport
   distinct from the explicitly selected diagnostic adapter.
6. **Preserve compatibility before integration.** Keep the Classic keyboard
   90-packet/23-report proof, original Boot keyboard/mouse semantics and all
   qualified sensor/data profile controls. Add meaningful new BLE negatives
   and run affected ESP32/ESP32-C3/ESP32-S3 regressions before integration.
   Preserve installed QEMU, previous backups, consumer-pinned FIFO/C3 inputs
   and all historical negative evidence. No automatic merge, push or promotion.

## Firmware/LCD ownership

The requested LCD list of **all discovered Classic and LE devices** belongs
to the PowerManga firmware lane. Its current BLE game/full-screen menu work
is isolated on `codex/bluetooth-ble-game`; earlier radio-scan work remains
separate history. QEMU should supply deterministic, bounded discovery fixtures for that
consumer and preserve bearer/address-type/identity distinctions. Firmware owns
LCD layout, enumeration/deduplication, explicit association and real-radio
validation. Neither the display nor a synthetic QEMU peer proves physical
keyboard compatibility. This plan grants no physical/COM access.

## Normative sources and release gates

Use pinned official Core LE HCI/ATT/GATT definitions, the
[HID Service 1.0 specification and mandatory errata](https://www.bluetooth.com/specifications/specs/human-interface-device-service-1-0/)
and [HID over GATT Profile](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/HOGP_v1.0/out/en/index-en.html),
plus the exact installed SDK host/example sources. Verify required properties,
permissions, Report Reference/CCCD/Protocol Mode behavior and security rules
before implementation; no full-conformance claim is made by this roadmap.

For this explicitly resumed scope, freeze the HCI/GATT/security/firmware
contracts before changing their corresponding paths, and prepare new finite
source-bound workload proposals. Preserve first failures and actual terminal/
pin/Job closure. The initial physical reference is the owner's BLE game image
`d44a6b4076dda9e999485e06324d925e6c54d21d`, which boots but has not yet paired;
it must not be silently replaced with an internal-controller substitute.
No hardware, host Bluetooth, installed-runtime promotion or unrelated task
resumption follows from this BLE work.
