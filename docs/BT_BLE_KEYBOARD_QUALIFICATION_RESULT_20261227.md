# BLE keyboard qualification result

Status: **PASS for the bounded synthetic BLE HIDS / real-NimBLE restored-store
baseline** at implementation `5bbe63e7b576296ce420e7f15223beaab8ed19fb`.

| Selection | Collected outcome |
| --- | --- |
| Windows provider | Build07 six products pass; main rehashed all 15128 inputs and products. |
| Model and existing-model regressions | 71 accepted logical invocations across 72 attempts, including ESP32/C3/S3, old profiles and peripherals; the original HIDS cleanup-oracle negative is retained, with its corrected three-subcase follow-up positive. |
| Strict SDK06 / firmware `73f363fc77` | Matching input, remote held/modifier clear, normal ROM reset, read-only persisted-store restore, reconnect/release/local disconnect pass. Missing/wrong/auth0/inconsistent-SC15 cases all reject input and return READY. |
| Compatible SDK07 / firmware `fdf1de5e39` | Matching full lifecycle and separate auth0/keysize16 initial input pass. Missing/wrong-store cases reject input. |
| Closure and protections | All nine final fresh-store guest cases pass actual pipe EOF, child 0, reader join, unchanged full inputs/SDK inventory and final Job 0. Installed 28 files, two snapshots, FIFO and clean C3 source are unchanged. |

This uses explicit public pre-provisioned fixtures and genuine SDK host,
store, HOGP parser and application decoder paths. First pairing/SMP,
cryptographic/RF interoperability, RPA/identity resolution, valid legacy
7..15-byte guest keys, multi-peer virtual air and full game/menu integration
remain outside this collected baseline. No installation, implementation
merge or push occurred. Source and detailed topic evidence are frozen at
`99433f487f51acf94c5b86b36ad443d5ba2760e5`; the
[canonical aggregate](validation/bt-ble-keyboard-qualification-20261227.json)
retains every earlier negative. Execution/private-result fingerprints in
local evidence require separate classification before any future publication.

The following paragraphs preserve historical and intermediate checkpoints;
their pending statements describe those earlier stages. Historical
native-positive implementation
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
its separate 71-invocation functional selection passed: six linked-unit and
UART2/QMP invocations, 46 model/ISA/reset invocations, nine core/peripheral
controllers and ten IO controllers. This includes ESP32, ESP32-C3 and ESP32-S3
regressions. The old Classic proof retains 90 packets/23 reports; the new
HIDS wire proof covers 58 packets/four reports and a rejected-encryption
case with zero reports. These are synthetic functional results, not RF or
physical timing measurements.

SDK01 preserves the unused controller-only header compile failure, with all
50349 producer before/after pins unchanged and natural closure. SDK02 never
ran. SDK03 compiled the real controller-disabled NimBLE/UART2 diagnostic:
main independently rehashed all 50349 inputs and seven products, verified
the unchanged complete SDK inventory and natural final Job 0. Its 301136-byte
application is `1f70549e718b45c2eec9d79b4b8487e470284b472cc5323866743d03f59486d6`.
This is a known-old-port artifact, not a repaired security port.
The firmware owner's review at PowerManga `851630db6d` contains no runtime
fix: failed pending-open completion and shared-semaphore ordering require
a separate identity-bound repair. Application SECURITY 5 is distinct from
HCI status 0x05; no original physical rejection code is inferred.

Guest03 actually used ordinary ROM/raw MTD and the corrected Build05.
Official offline image merging matched the prepared 4-MiB layout with blank
NVS. Genuine NimBLE reached READY, discovered and selected the synthetic
peer, then remained CONNECTING/error 0 until the receipt deadline, before
HID input. No security rejection or emulator cause is established. Monitor
identity was verified; natural guest exit and actual console EOF were false,
so owned cleanup was required. The outer owner closed with Job 0 and unchanged
inputs. The exact QEMU child terminal was not persisted. Preserve this
negative and its collection limitation; Guest01/02 never ran.

Main independently rehashed the 65512 union inputs across the functional and
diagnostic packets, checked all declared result hashes and confirmed all 28
installed files, both rollback snapshots, FIFO runtime and clean C3 source
still match the protection baseline.

The [aggregate record](validation/bt-ble-keyboard-qualification-20261227.json)
binds sources, manifests, receipts and logs. The
[NimBLE source review](BT_BLE_NIMBLE_TRANSPORT_REVIEW_20261227.md) binds the
SDK seam. Historical negatives, expected failures and never-run capsules
remain immutable. Native01/04 and SDK02 never ran.

The immutable SDK03 policy is Strict. The human's later Compatible policy
choice belongs to a separate firmware source/configuration handoff; it does
not change the expectations of these frozen Strict cases.

The firmware owner has since reported source/native checkpoint `73f363fc77`,
with a dedicated lifecycle helper/header and named policies, then physical
target qualification. Its QEMU guest remains unqualified and it does not
replace Guest03 retrospectively.

Independent pinned SDK review found a concrete controller boundary: central
remote-features completion requests remote-version information before it
dispatches application CONNECT. Native08 reproduces the earlier model's
unsupported-command response in both modes. Native09 confirms the focused
HIDS-only correction at `ee17c37c9ff8dd31f300aa1dab935745810733ec`: syntax,
six strict compiles and 18/15/9 groups per mode, with 3350 HIDS guards.
Main rehashed all pins and six products for both packets. The relevant
[Core sections](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host-controller-interface/host-controller-interface-functional-specification.html)
are Vol 4 E 7.1.23, 7.7.12, 4.4 and 6.27. Guest03 did not record its actual
opcode, so this source finding does not prove its sole runtime cause.

SDK04 retains a separate pre-controller launcher-path negative, with no
configure/compiler result and all 50351 inputs unchanged. SDK05's corrected
launcher completed compilation, but its effective-configuration guard failed:
the numeric non-prompt log maximum did not select INFO. Its complete producer
before/after pins and SDK inventory are unchanged, natural Job 0. SDK06
selects the actual INFO Kconfig choice and verifies it before the application
build; the Strict compiled-source delta is limited to that diagnostic choice.
Main reviewed the exact dependency-map delta and changed bytes. The
reset-aware query/child/EOF controller is separately pinned; no consumed
artifact is modified. SDK06 passed all required configuration,
symbol, compiler-definition and partition guards. Main verified its seven
products, 70 critical pins and complete SDK inventory; the producer's full
50351 before/after checks are unchanged with natural Job 0.

Build06 compiled the exact Native09 source. Main rehashed all 15125 inputs
and six products, then verified all 71 fresh runtime02 result hashes and
child reports: backend 6, smoke 46, core 9, IO 10, including ESP32/C3/S3.
Current HIDS wire results are 62 packets/four reports; rejected encryption
uses 16 packets/zero reports. Installed files, both rollback snapshots, FIFO
runtime and clean C3 source still match the protection baseline.

Guest04 is a distinct retained negative on these artifacts. Genuine CONNECT
and encryption-change callbacks return status 0; the real host reports
encrypted/authenticated/bonded, key size 16, with explicit Strict policy for
the public pre-provisioned fixture. Before HID input, the pinned SDK asserts
at `hci_h4_sm_rx`, `hci_h4.c:292`, `rc>=0`. This is the header stage; allocation
or event-size failure remain alternatives until actual header/pool evidence.
The child exits 0 under `-no-reboot` after the firmware panic, without a QMP
quit or forced cleanup; the console reports reset 10054, not actual EOF.
The case is failed despite child 0. Reader/owner close and full 65497 producer
guards/inventory are retained, natural final Job 0. No radio/cipher or input
acceptance follows from the synthetic restored-key state.

Guest05 changes only the existing UART launch property to default
`fast-rx=off` on the same binaries and pristine image. It also reports the
successful stored-key state and the same header assertion before input,
with all 65497 producer pins unchanged and natural final Job 0. This pair
shows no resolving difference; it does not attribute a fast-receive defect.

Debug02 completed the numeric assertion-stop observation on the same image:
ACL packet type 2, four-byte header, declared payload 10, allocation absent,
ACL pool free 0 of 24. Command, regular-event and discardable-event pools
remain available. This establishes ACL allocation exhaustion at that point;
it does not identify a leak or oversized event. QEMU and GDB exited 0 after
owned quit without forced cleanup, GDB EOF and both reader joins are true.
Console reset 10054/EOF false still makes the diagnostic case fail despite
the useful completed observation. All 65621 producer pins and SDK/GDB
inventories are unchanged, final Job 0; no firmware/input PASS is inferred.
Debug01 was withdrawn before execution to bind the ESP32 debugger core.

Independent source review finds a concrete setup-order mismatch: the real
SDK enables controller-to-host flow before declaring host buffers; the
model rejects that order. SDK startup then omits its ACL-return callback,
and its enabled flow-control free hook returns without releasing blocks.
The [Core setup rules](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host-controller-interface/host-controller-interface-functional-specification.html)
permit either setup order. Native10 reproduced both model rejections with
exact status 0x12 in both modes: 17 declared rows, four expected failures.
Native11 confirms the HIDS-only correction at `5bbe63e7b5`: all 13 rows
positive, 18/15/10 groups per mode. Held output, one host credit, rejected
pending resize, silent completion, reset and old-profile boundaries pass.
Both packets retain unchanged 18829 producer pins, six rehashed products
and natural Job 0; main checked their local exports and every result row.
The guest did not capture the startup status/callback, so the source chain
still needs the fresh provider/firmware runtime differential.
No blind pool increase, disabled assert or vendor/security workaround is
selected. Input, disconnect, reset/reconnect and store gates remain open.

The current Compatible `fdf1de5e394df60f8323868c817f115116d3748c` export passed
SDK07's separate compiler-only gate. Its 335840-byte application is
`71659c767d0a1e01a2c578cdcd7b46bb553c2208f2e68883a19c0458fe30c3ff`.
Main verified seven products, 72 critical/local pins, actual named Compatible
configuration/compiler definitions and complete SDK inventory. All 50353
producer before/after inputs are unchanged, natural Job 0. No Compatible
guest/input result follows from compilation. Strict outcomes and the
single-peer scope remain unchanged. The old inconsistent SC/keysize15
negative is not a valid Compatible lower-keysize positive.
First pairing/SMP/RPA/RF remain unsupported or unqualified. The virtual-air
layer follows baseline milestones. Installed QEMU, rollback snapshots and
consumer runtimes remain protected; no merge or push is selected.

Build07 is independently collected at exact Native11 source `5bbe63e7b5`:
all 15128 inputs and six products rehashed, owner 0/no timeout/final Job 0.
Xtensa is `31d19f20f999f484a80c50e90a5cb22c3e56f58f1404c315e2de813d219cd3f5`.
Installed files, both rollback snapshots, FIFO and clean C3 source remain
unchanged. Runtime03 is a fresh 71-invocation selection with three HIDS VM
subcases. Its new final flow-subcase cleanup incorrectly requested a live
disconnect after an intentional HCI reset; retain that controller negative
and the earlier positives, then qualify a fresh HIDS-only correction.

Guest06 keeps SDK06 Strict, the same pristine image and normal ROM/raw MTD.
It reaches CONNECTED and decodes four paced key/release/modifier reports,
then a fifth held key/modifier. Real remote disconnect returns READY and
clears held and modifier state. Reports are 5, bad/error counters 0. All 51
numbered console queries complete; owned QMP quit succeeds, QEMU exits 0,
no forced cleanup occurs and the reader joins. TCP reset 10054/EOF false
alone preserves the overall negative. Full 65500 inputs and SDK inventory
are unchanged, final Job 0. This is a positive protocol/input differential,
not full game, reset/reconnect, first-pair/SMP/RF or final case acceptance.
The new log contains whitelisted aggregates only. A separately frozen owned
stdio-pipe UART0 console is the next collection scope; keep the original
TCP evidence and SDK/model/security bytes unchanged.
