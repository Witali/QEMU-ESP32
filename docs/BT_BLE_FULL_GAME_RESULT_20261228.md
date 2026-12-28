# Full-game BLE QEMU validation

The external-HCI full-game SDK build passes. The first full-game input case is
**negative** after a positive secure-menu and engine-loading prefix. A separate
observation identifies a failed 28,800-byte shot-buffer allocation, followed by
normal engine shutdown. Game input and gameplay remain unaccepted.

## Frozen scope

The qualified QEMU provider remains implementation
`5bbe63e7b576296ce420e7f15223beaab8ed19fb`, retained by the closed baseline
documentation tip `99433f487f51acf94c5b86b36ad443d5ba2760e5`.
Firmware source is `46d29306db6e813d2f7faadc73a61279c5829666`, runtime
`9d9fbbd4edb6d8e10b1c56a99030b1828df0273a`; the isolated diagnostic projection
is `f443d5f1a106d602aae744763de0e87e4705f7e2`. The first test uses source
`a1b0494c107548d17aeab1fdec95b9bf30bf15da`.

This is a separately named `CONFIG_PM_QEMU=n` project with genuine
controller-disabled NimBLE/UART2, Persistent/Compatible admission and a public
synthetic restored-store fixture. Production controller/security defaults are
unchanged. The selected full sound, ready605/SP63 data, M32 metadata reuse,
native ST7789, DAC and FatFS/SDSPI paths remain active. Flash menu copies,
FieldBuffer, touch, PSRAM and legacy QEMU audit/ASCII input operands are absent.

The [source plan](BT_BLE_FULL_GAME_SOURCE_PLAN_20261228.md) records the exact
resource/SD contracts. Ordinary ROM boots a merged 4 MiB image with initially
blank NVS. The 32 MiB FAT seed contains the current byte-exact 142-resource cold
pack; each guest uses disposable Flash/SD copies. Two CPUs and virtual DAC
22050 Hz/volume100 are explicit, with host audio disabled.

## SDK collection

SDK03 completed the 1119-step graph and all configuration, source-operand,
host/store/decoder, symbol and partition checks. Main independently rehashed
all 51,397 immutable inputs, the complete 31,837-file SDK inventory and eight
products after collection. The one combined SDK child and its owner returned zero, without timeout
or forced cleanup; the private Job naturally reached zero processes.

| Actual artifact/accounting | Result |
| --- | --- |
| Diagnostic application | 3,920,864 bytes; eight product sizes/hashes independently verified in retained local evidence |
| ELF | Actual 32-bit little-endian Xtensa image |
| Factory partition | Offset `0x10000`, capacity `0x3f0000`; 207,904 bytes spare |
| Allocated ELF DRAM / IRAM sections | 99,196 / 62,604 bytes |
| Actual static audio / Bluetooth owner stack symbols | 6,016 / 4,096 bytes |
| Effective main-task stack | 6,144 bytes, preserving the real worker defaults |

The topic SDK evidence checkpoint is
`db0a62230fdff4ebc5f238a4ef2a525c2d4edda9`. The owner's separate
internal-controller UI hardware application is 4,093,840 bytes; it is a
different build scope. Its nine semantic child terminals are not a child-count
claim for this one-child diagnostic producer. Private execution/product/owner
fingerprints and operational paths are excluded from this summary.

SDK01 was never launched. SDK02 stopped after reconfiguration at a wrong test
expectation of an 8192-byte main stack; application compilation was not reached.
Its retained tree also exposed a CMakeCache parser that admitted newlines in
keys. SDK03 changes only those two verifier errors and fresh capsule paths;
the firmware recipe was preserved. Both results remain distinct.

## First ordinary-ROM guest

Guest01 used one fresh-store case. Official offline image merging matched the
independently assembled layout. The following stages were observed:

- A complete one-peer generic `PMBT LIST/DEVICE/END` generation and real
  `SELECT 1` / `CONNECT 1` owner acknowledgements.
- Actual SDK security metadata: status0, lookup0, encrypted1, authenticated1,
  bonded1, key size16 and Compatible1.
- Native LCD snapshots, storage/audio initialization and the actual
  `PMBT GAME_HANDOFF` receipt. The first engine observation had movie1,
  ticks0, seven input-merge polls and no input edges.

Only the first Enter notification was injected. The next engine query reached
its observation deadline at the frozen helper's line104; its process-exit
predicate is line103. No Enter receipt, engine transition or Right stage was
accepted. Final model counters show one report, no model fault and a cleared
link; the safe firmware log records disconnect reason531. Those facts do not
identify the original engine failure or establish an emulator defect.

The verified monitor subsequently accepted the controller's QMP quit. QEMU
then returned zero with real pipe EOF and a joined reader, without forced
cleanup. This is controlled collection after a negative observation, not proof
of spontaneous QEMU termination or a successful game test.

The outer owner returned one without hitting its own timeout, naturally
collected its Job to zero and verified all 66,548 inputs unchanged. Main
independently repeated that complete input check, SDK inventory/worker outcome
review and snapshot hash checks.

## Allocation failure observation

Observe02 changes only console observation and its expected-result verifier,
using the same SDK, provider and pristine Flash/SD inputs. Classifier source
`772b0e804ecfbf087eecf7c83356aab06a7052b2` admits bounded original
basename/line/static-function identities and a fixed engine-stopped marker.
Variable bodies, paths, panic dumps and pre-Enter errors are excluded. Source,
redaction, epoch and real anonymous-pipe controls passed before execution.

The actual post-first-Enter sequence is:

| Observed source identity | Exact selected-source meaning |
| --- | --- |
| `tools.c:147 memory_allocation` | `malloc(memsize)` returned NULL |
| `shots.c:92 shots_once_init` | Allocation of `MAX_OF_SHOTS * sizeof(shot_struct)` failed; initialization returns FALSE |
| Fixed engine-stopped marker | The application takes its existing stop/cleanup path |

Main independently checked the two actual compiler source operands against the
earlier generated-source hashes. The selected `shots.h` defines 400 shots and
the compiler database has no count override. Five matching type definitions in
the existing ELF's DWARF all give `sizeof(shot_struct) = 72`. The corresponding
request is therefore **28,800 bytes**, excluding allocator overhead. This is
an inspection of existing compiled metadata, without another compiler or guest.

The failed allocation is established; available heap, largest free block and
fragmentation at that instant are unmeasured. The observation's temporal cut
does not prove that Enter caused the shortage or that QEMU/Bluetooth failed.
Reducing shot capacity, sound/resources, security or adding model RAM is not an
accepted repair.

The observation controller retains exit1, `passed=false` and `guestPass=false`.
Its proof worker and owner return zero only for the declared diagnostic
completion. Actual owned QMP quit, child0, pipe EOF, reader join and natural
Job0 are collected without timeout or forced cleanup. Main independently
rechecked all 66,548 inputs and the complete SDK inventory. The clean topic
evidence checkpoint is `2c4c78074c6014432f7e56003f93dc9e0df63405`.

## Repair gate and protection

The human requests a genuine allocation repair agreed with the firmware owner,
preserving full sound and security, then successful full-game QEMU input
validation after physical testing. Source-only repair contract
`75c1a49b40f6cf2d877a8a7a04cbf0da48733d70` preserves 400 shots, the selected
full resource/audio recipe and genuine host admission. Main checked its memory
capability constraints against the pinned SDK source: the current mixed
float/halfword/boolean layout cannot simply be placed in memory that only
guarantees 32-bit accesses. No runtime heap budget or production repair is
claimed by that plan.

The unwired numeric observation reference at
`4a6b6ff03afcee6bcbb9fc9bde4ace26035fc49d` has a separate source/API review.
It uses the retained allocator's matching `DEFAULT | INTERNAL` capabilities,
caller-owned numeric storage and no logging, registration or allocation.
It is uncompiled and measures nothing by itself; its values would be
non-atomic observations after allocator return.

Dedicated firmware RAM/layout research now owns candidate shot/sprite changes.
The firmware root separately prepares a minimal physical BLE keyboard display
test without game data and retains device authority. No reduced-layout ABI or
allocation repair is qualified by this QEMU baseline.

The firmware owner temporarily cleared the physical timing hold for host work
after reporting all device actors closed. This followed the human's request to
compile/test the neighboring storage optimization while preserving original
game logic and pixels. After native02 closed, the human returned for physical
keyboard testing; new optional native/SDK/VM starts are held again pending the
owner's actual window status. Physical/install/publication authority is unchanged.

The candidate source is
`df470c231c08dde29f78b3e00c85edd16de85251`. Its selected implementations are
Original, Bitfields and Compact16: header reordering/Boolean bitfields, with a
16-bit curve index only in Compact16. Expected Xtensa sizes are 72/68/64 bytes,
alignment4, pending actual ABI verification; previous/next remain pointers.
Smaller descriptor/indexed-link fixtures are unselected proposals.

Exporter `3fb33fd9e68949c224246773d6d44eb6bc6f0c46` has an independent
source-only review: each mode contains 1,081 exact Git originals, six reversible
external-HCI/configuration seams and five diagnostic additions (1,086 selected,
projected and added inputs). No unrelated research material is exported. All
92 Original generated files equal the retained generation; candidates differ
only at `shots.h` and `manifest.json`, with unchanged generated C. All 14
selected resource authorities/copies and the SD seed remain unchanged.

The research owner prepares the fresh native/target ABI and actual production
canonical-state/RNG/render/PCM comparison. The sole QEMU lane prepares a narrow
mode-aware export using the prior selected filenames plus required runtime
helpers, rather than importing unrelated research material. No old export,
configured cache or consumed grant is reusable. A field-storage fixture alone
does not prove game-handler, pixel or sound equivalence. If Original cannot
initialize, its negative cannot serve as a successful gameplay pixel oracle;
any playable reference/harness needs its own explicit scope and real production
render/audio coverage.

### First conservative native/ABI attempt

Main reviewed the exact six-command native02 case, all 61,606 inputs, actual
Windows target-command parsing/reversal, isolated products and finite ownership.
The two host compiles and two fixture runs returned zero, with **231,985
always-on checks in each ordinary/NDEBUG run**. This is a field/Float32/list-model
fixture, not production-handler, pixel or PCM equivalence.

The first target spawn raised `OSError` before a PID or terminal was obtained.
No target compiler ran and no candidate ABI was measured. The remaining command
was not attempted. The controller returned one, with unchanged before/after
inputs, no timeout or forced cleanup, and natural Job0. Its independent
collector correctly remains invalid with `actual_child_terminal`; this is
neither a passing experiment nor a validated negative collection.

Main independently rechecked all 61,606 current inputs and 13 actual products,
preserving four launched children versus five attempts. Static inspection finds
an AMD64 PE target executable and an approximately 18.2k-unit command below the
Windows limit; it establishes no specific launch cause. Original errno/winerror
was not recorded and cannot be reconstructed. The case remains immutable. A
future fresh diagnostic must preserve safe spawn-error metadata and distinguish
attempted from actually created children; no unchanged retry is authorized.

Root conditionally permits review of one fresh firmware SDK proposal and one
initial full-game/HIDS guest after positive prerequisite collection. No case is
released by this document. A fresh Compact16 SDK build may itself establish
the selected target ABI/all-consumer compilation evidence after positive
current-source range and declared production canonical/render/PCM comparison.
The actual 32-bit build must prove the exact header/manifest is selected and its
64-byte slot, 4-byte alignment/pointers and 2-byte curve-index guards are active in real
consumers. Bind the mode in direct-IDF argv, cache and diagnostic identity;
use fresh objects and actual dependency/ELF evidence. Do not fabricate a
physical rollout receipt. This combines compile-time proof with the new SDK
case; it neither qualifies Bitfields nor replaces native02's retained negative.
No guest follows until that SDK result is actually collected positive.

The source-reviewed metadata reader at
`1f7cfb33a350a31a1fbf328090aae5a52b120558` checks actual ELF/header/CCDB
bindings. Independent checks on the retained Original image find five complete
72-byte definitions and all five Float32 fields; declaration-only metadata is
skipped, incomplete definitions and a false Compact16 label are rejected.
This is not new target execution or candidate ABI proof. The reader explicitly
does not infer alignment from missing DWARF attributes or prove a fresh build
and guard activation from an old ELF.

Exact source/range/ABI/equivalence checks, current
host-load assessment, renewed physical-window clearance, full recipe/configuration
and fresh finite ownership remain required. The original failures and all 400
slots, sound/resources,
Float32 values, genuine security/store and provider/RAM limits are preserved.

After native02 observation collection, all 28 installed QEMU files, both complete
ten-file
rollback snapshots, FIFO binary and clean pinned C3 consumer still match the
protected baseline. No runtime installation, implementation merge, push or
physical action occurred. The earlier 71 accepted provider regression
selections and nine minimal-host restored-store cases remain their original
separate qualifications. First pairing/SMP, RF/cipher compatibility, physical
latency, full-game reset/reconnect and gameplay remain unproved.
