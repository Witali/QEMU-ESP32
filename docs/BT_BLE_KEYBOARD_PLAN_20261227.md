# Paused BLE keyboard roadmap

Status: **plan only**. The human explicitly requests adding BLE keyboard
support to the roadmap while implementation, experiments, builds and guests
remain paused. This checkpoint authorizes none of those workloads, no runtime
replacement and no device/COM action. PowerManga main retains physical ownership.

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

## Separate implementation stages after explicit resume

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
to the PowerManga firmware lane and its isolated `codex/bluetooth-radio-scan`
work. QEMU should supply deterministic, bounded discovery fixtures for that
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

After an explicit human resume, first read current instructions, owner pause
receipts and this plan, freeze the HCI/GATT/security/firmware contracts, then
prepare finite source-bound proposals. Preserve first failures and actual
terminal/pin/Job closure. No implementation, compiler, native/guest execution,
host Bluetooth or hardware operation starts from this plan-only update.
