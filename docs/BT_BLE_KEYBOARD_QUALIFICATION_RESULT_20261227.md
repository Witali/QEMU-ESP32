# BLE keyboard qualification progress

Status: corrected HIDS/Rand native and QEMU/Windows syntax proof passed.
Final provider and genuine firmware acceptance remain open. The current
native-positive implementation is
`1b38e18a3d9d24d18148da1b1223a77969d92806`; the compiled limited baseline
is `03818b0d5a6359f5482257c893b2fe80333257eb`.

Native02/03 retain the discovery permission-filter proof and correction.
Native05 passed the actual QEMU-header syntax check, six strict compilations
and both ordinary/NDEBUG suites after the Windows helper rename and LE Rand
addition. Native06 then reproduced the missing authentication-failure
disconnect in both modes. Native07 confirms that focused correction:
18 keyboard, 15 prior-profile and 8 HIDS groups per mode, 2759 HIDS guards
and a 9936-byte host context. Main independently rehashed all 18829 inputs
and six products, checked every declared row and natural final Job 0.
These are host-native measurements, not ESP32 heap/timing results.

Build03 preserves the test helper's Windows namespace compiler failure.
Build04 compiled both architectures, the ESP driver and all three BT tests;
main rehashed all 15124 inputs and six products. Its known failure-scenario
gap prevents final acceptance. Build05 compiled all six products from the
corrected implementation. Main independently rehashed its 15125 inputs and
six products, checked terminal 0 and natural final Job 0. The Xtensa product
is `94efacfbcbba3b187c04bd9597151a69c4e7854a341b24390a98650e5d9d8abd`;
the separate 71-invocation functional selection is prepared, not yet passed.

SDK01 preserves the unused controller-only header compile failure, with all
50349 producer before/after pins unchanged and natural closure. SDK02 never
ran. SDK03 compiled the real controller-disabled NimBLE/UART2 diagnostic:
main independently rehashed all 50349 inputs and seven products, verified
the unchanged complete SDK inventory and natural final Job 0. Its 301136-byte
application is `1f70549e718b45c2eec9d79b4b8487e470284b472cc5323866743d03f59486d6`.
This is a compile-only known-old-port artifact for a limited initial genuine
host/input witness. It is not a repaired security port or guest PASS.
The firmware owner's review at PowerManga `851630db6d` contains no runtime
fix: failed pending-open completion and shared-semaphore ordering require
a separate identity-bound repair. Application SECURITY 5 is distinct from
HCI status 0x05; no original physical rejection code is inferred.

The [aggregate record](validation/bt-ble-keyboard-qualification-20261227.json)
binds sources, manifests, receipts and logs. The
[NimBLE source review](BT_BLE_NIMBLE_TRANSPORT_REVIEW_20261227.md) binds the
SDK seam. Historical negatives, expected failures and never-run capsules
remain immutable. Native01/04 and SDK02 never ran.

The immutable SDK03 policy is Strict. The human's later Compatible policy
choice belongs to a separate firmware source/configuration handoff; it does
not change the expectations of these frozen Strict cases.

Next: collect actual UART2/model/ESP32/C3/S3 regressions on Build05, collect
the limited ordinary-ROM diagnostic, then consume the
firmware owner's actual repaired source for full admission/reset/reconnect.
First pairing/SMP/RPA/RF remain unsupported or unqualified. The virtual-air
layer follows baseline milestones. Installed QEMU, rollback snapshots and
consumer runtimes remain protected; no merge or push is selected.
