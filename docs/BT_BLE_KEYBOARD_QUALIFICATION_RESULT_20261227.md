# BLE keyboard qualification progress

Status: native proof passed; full QEMU and firmware qualification remains open.
The opt-in implementation is `9989173fe0b7845ad2d44c183620d3d64fb39267`
on `codex/ble-keyboard-qemu`, based on qualified profile tip
`d6ba7293aaf068bcefbc821200d52b88f5c09290`.

Native02 preserved the first demonstrated HIDS discovery defect: Find By Type
Value returned permission errors instead of filtering inaccessible attributes.
The separate control failed as expected in both modes; all baseline suites
passed. The focused correction was then confirmed by Native03.

Native03 passed six strict C11/O2 compilations and six complete suites:
Classic keyboard 18, prior profiles 15 and HIDS 6 in ordinary/NDEBUG modes.
HIDS passed 2335 guards per mode, with host context 9920 bytes. These are native
host measurements, not ESP32 heap or timing results. Independent main review
rehashed all 3361 inputs and all six products, checked every declared row and
verified exit 0, no timeout and natural final Job 0 for both cases. Native01
was never run. Old receipts/logs and expected failures remain immutable.

The [aggregate record](validation/bt-ble-keyboard-qualification-20261227.json)
binds exact sources, manifests, receipts and logs. The
[NimBLE source review](BT_BLE_NIMBLE_TRANSPORT_REVIEW_20261227.md) separately
binds the real firmware/SDK seam. No candidate build, UART2 model regression,
ESP32/C3/S3 matrix or ordinary-ROM/MTD firmware PASS is inferred here.

Next: build the exact candidate, run the model/regression gates and execute
the separately frozen genuine NimBLE/HOGP guest. Preserve the physical
security checks and distinguish a public pre-provisioned host-admission
fixture from first pairing/SMP/radio validation. Installed QEMU, rollback
snapshots and consumer runtimes remain protected; no merge or push is selected.
