# Full-game BLE QEMU validation

All six current host Full comparisons pass: Original, Bitfields and Compact16
in ordinary/NDEBUG modes preserve the declared state, RNG, pixels, palette and
complete PCM. Compact16's independently compiled target slot is 64 bytes for
400 shots, saving 3,200 payload bytes. That saving is insufficient in the
measured QEMU case: a genuine 25,600-byte shot allocation still returns NULL.
Target gameplay and ship movement remain unaccepted.

## Current independently collected outcomes

The positive host witness uses source
`400a2b6c353fc6abc87e3101a3f4358ec044a68e`; sanitized current result and the
explicit host-witness correction are retained at
`efdc5ee367bb4fb4a136c3ad0c8b7b3c0c498afa`. Main independently verifies all
36,475 inputs, 41 products, six actual compiler/native pairs with twelve zero
terminals, natural Job0 and complete controller/owner budgets, without timeout
or forced cleanup. No native program is rerun for that collection.

Each arm executes 5,434 updates and 5,439 complete PCM jobs including five
warmups. The immutable 587,764,986-byte baseline has 1,054,126 events. Its
456,431 complete PNC requests join exactly to 102,786 legacy events and 353,645
direct-star requests. The typed bounded-reader probe proves three actual
pre-read/rejection/recovery phases before the storage callback, with restored
byte equality and all four engine updates retained. State/RNG/resource/frame/
raster/palette/PCM remains byte-strict; only the proven live shot-block delta
in the heap witness is canonicalized, with independent raw/liveness CSV data.

| Host mode, both ordinary and NDEBUG | Actual slot / alignment | Raw requested heap peak | Comparison |
| --- | --- | ---: | --- |
| Original | 96 / 8 bytes | 192,347 bytes | Pass |
| Bitfields | 88 / 8 bytes | 189,147 bytes | Pass |
| Compact16 | 88 / 8 bytes | 189,147 bytes | Pass |

These host sizes and requested-byte peaks are not ESP32 layout, RSS or free
heap. Actual target Original/Compact16 slots are 72/64 bytes with four-byte
pointers/alignment; Bitfields68 target is still unmeasured. Maximum observed
occupancy is 49 shots, 15 enemies and 14 voices; capacity remains 400 shots and
16 voices. The test is finite current-resource/scenario coverage, not every
level, all-active capacity, physical timing or target-heap qualification.

The firmware owner explicitly permitted one separately named functional
measurement before Full acceptance while its obsolete host fault fixture was
being corrected. It consumes the one initial guest; the earlier proposals
remain mutually exclusive and never run. Actual controller source
`092957f5797cf8015068d4983c1bf8c6b5f2915f` requires real HIDS-driven Play,
ship-X/tick movement and release on the unchanged Compact16 SDK/provider/data.

That measurement is now independently collected **negative**: all 66,560
inputs, complete 31,837-file SDK inventory and owned closure checks pass.
Ordinary ROM, genuine secure menu and `GAME_HANDOFF` succeed. After the first
Enter report, retained source identities are `tools.c:147 memory_allocation`,
`shots.c:92 shots_once_init`, then engine stop and a query deadline. The
collected target ABI and exact init operand bind the failed payload to
400 * 64 = 25,600 bytes, excluding allocator overhead. No Play/ship movement
is observed. That functional measurement did not record total free heap or
largest block; the separate observer below now supplies those values.

Official image merging succeeds; controller/owner return one for the failed
functional observation. The verified QMP quit then gives actual QEMU child0,
pipe EOF, joined reader and Job0, without timeout or forced cleanup. This is
controlled collection, not spontaneous emulator exit. The measurement's
repair/equivalence/final-acceptance flags stay false; the later independent
Full positive does not retroactively relabel that target failure.

The next named source proposal at
`45cab7398e2336eff5ed60eb4c40bafdb22b5b26` preserves genuine malloc and inserts
one exact reversible failure-only call. The reviewed public helper records
request, matching `DEFAULT | INTERNAL` capabilities6144, free and largest
block after return and before existing console output. It registers no
allocator callback, allocates no memory itself and emits no pointers/payloads.
Per-heap locks and other tasks make this an after-return, racing, non-atomic
snapshot. Thirteen pure reversal/privacy/epoch controls pass.

The fresh observer SDK is now independently collected positive: all 51,415
inputs, the complete 31,837-file SDK inventory and eight actual products match.
The actual 1,010 compile operands include the two capture/output consumers and
the sole projected failure-site operand; all 92 original generated engine
files remain byte-identical. The linked target still has 22 matching complete
shot definitions, 64-byte slots, signed two-byte curve index, four-byte pointers,
five Float32 fields and the active four-byte alignment compiler guard.

Both allocated DRAM and IRAM section addresses/sizes and the 4,096/6,016-byte
BLE/audio stacks exactly match the prior Compact16 application. The observer
adds 224 application bytes in Flash, reaching 3,921,104 bytes with 207,664 bytes
of factory space remaining. No compiler/owner timeout or forced cleanup occurs;
SDK and owner terminate zero with natural Job0. This footprint comparison does
not measure runtime heap or make the after-return snapshot atomic.

The separately named product-bound numerical observation is now independently
collected. All 66,569 inputs and the complete SDK inventory remain unchanged;
the copied Flash starts with blank NVS and the SD/provider is unchanged. One
real HIDS Enter reaches the allocation/shot-init/engine-stop sequence.

| Field captured after malloc returned NULL | Observed value |
| --- | ---: |
| Requested bytes | 25,600 |
| Matching capability mask, DEFAULT plus INTERNAL | 6,144 |
| Total free bytes | 20,344 |
| Largest free block, bytes | 19,456 |

At this sampled time the total is 5,256 bytes below the request and the largest
block is 6,144 bytes below it. The per-heap, after-return snapshot may race with
other tasks; it does not classify the allocator's exact instantaneous state.
The existing 1,280-byte SharedMapped palette saving or new 512-byte wire-palette
proposal alone cannot establish sufficient capacity. Neither gross savings nor
this first failed request establishes the complete remaining game-init budget.
The actual selected `inits_game.c` calls enemies/options/explosions/guns and
other initializers after shots; their demands/lifetimes still need accounting.

Read-only inspection of complete types in the actual target ELF and the
selected generated consumers gives the following nominal later requests.

| Later pool | Preserved count | Target type bytes | Payload bytes |
| --- | ---: | ---: | ---: |
| Enemies | 180 | 112 | 20,160 |
| Explosions | 200 | 40 | 8,000 |
| Extra guns | 2 | 52 | 104 |
| Shockwaves | 20 | 28 | 560 |
| Satellites | 5 | 48 | 240 |

These five payloads total 29,064 bytes, excluding options, curves, circles,
temporary/resource buffers and allocator overhead. They are nominal selected
source/ABI demands, not a measured additional live peak. Existing allocations,
retirement, reuse and mapped resource lifetimes must be traced before combining
them with the observed free-heap snapshot. No compiler or guest is run for this
metadata inspection, and no capacity changes are proposed.

The retained identities are `tools.c:149 memory_allocation` and
`shots.c:92 shots_once_init`, then the fixed engine-stop marker. Official merge,
diagnostic worker and owner return zero; the expected functional controller
exit remains one. Owned QMP quit, actual child0, pipe EOF, reader join and Job0
all pass without timeout or forced cleanup. The single slot is released and
no identical retry follows. Diagnostic completion is true; game, repair,
production-equivalence and final-acceptance flags remain false. A genuine
source/lifetime or Flash repair, matched behavior proof and later real gameplay
witness are still required with full sound, security, Float32 and 400 shots.

Ready SharedMapped palette source is separately identified by
`7b2b72f0eef52e4f465f0572d67e86f81bfa296d` plus ready605 composition
`a38de651eb617a2f92b532b98981daf842962b2a`, with named selection
`PM_ENGINE_PALETTE_STORAGE=SharedMapped`. Its prior matched target links save
1,280 static DRAM bytes and add 192 application bytes. No combined
Compact16/SharedMapped Full/target result or measured free/largest increase is
inferred. Measure the actual heap context and explicitly compose/review the
current sources; preserve full sound, resources, Float32, security and 400 shots.

The following sections preserve the original scope and earlier checkpoints;
their pending comparison/ordering statements are historical. Current Full
acceptance, the separate target negative and the numeric-diagnostic next step
are stated above. No runtime installation, physical action or publication is
authorized by this report.

## Original scope and retained checkpoints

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

## Current Compact16 result and functional gate

Firmware source `df470c231c08dde29f78b3e00c85edd16de85251` is exported by
`3fb33fd9e68949c224246773d6d44eb6bc6f0c46`; the reviewed metadata reader is
`1f7cfb33a350a31a1fbf328090aae5a52b120558`. The sanitized topic result is at
`22dffbaacc7230778173e7d72e49702d13cbb589`.

One compiler-only experiment was explicitly admitted while the production
comparison was pending. Main independently rehashed all 51,406 inputs, the
complete 31,837-file SDK and eight products. SDK and owner terminals are zero,
with natural Job0, no timeout or forced cleanup. All 1,008 selected compiler
operands/semantic flags match Original after fresh paths, version and actual
object destinations are accounted for. Of 92 checked generated files, only
`shots.h` and `manifest.json` change. Full sound, resources, security/store,
Float32, two CPUs and model RAM capacity remain unchanged.

| Actual target/collection evidence | Compact16 |
| --- | --- |
| Target | Little-endian Xtensa32, four-byte pointers |
| Complete header-bound definitions | 22, including selected `shots.c` |
| Shot slot / curve index | 64 bytes / signed two-byte index |
| Alignment | Four, enforced by active guards in successful fresh compilation; no DWARF alignment inference |
| Float32 fields | `angle`, `velocity`, `spr.xcoord`, `spr.ycoord`, `spr.speed` |
| Payload for 400 shots | 25,600 versus 28,800 bytes; reduction 3,200 excluding allocator overhead |
| Application / factory spare | 3,920,880 / 207,888 bytes |
| Allocated ELF DRAM / IRAM | 99,196 / 62,604 bytes, unchanged |
| Static audio / Bluetooth stack | 6,016 / 4,096 bytes, unchanged |

Original's measured target size remains 72 bytes. Bitfields still has an
unmeasured 68-byte target expectation. The pinned source/loader
audit bounds declared curve-index stores to 0..2000 including the terminal
value; current shot curves contain 118 points. This supports the declared
current source/data domain, not arbitrary future packs/callers. Available heap,
largest block and successful initialization remain unmeasured.

The current Full comparison uses source
`400a2b6c353fc6abc87e3101a3f4358ec044a68e`, always-on checks and current
production resources/RNG/raster/audio. Six Original/Bitfields/Compact16
ordinary/NDEBUG arms preserve strict state, pixels, palette and complete PCM.
Only the attributed live shot-block byte difference is canonicalized, with
separate raw/liveness CSV evidence. Host ABI/heap observations are separate
from target ABI and heap.

Earlier unexecuted drafts remain immutable. Revision03 fixes complete
controller/owner budget accounting and CSV digest binding. After independent
review of 33,376 inputs and six 71-translation-unit graphs, it actually runs
once: the first Original compiler returns one at `pm_star_view.c:37`, unable
to find `pm_star_view_frames.inc`. No native child or later arm runs. The
independent collector records a valid negative, unchanged inputs and natural
Job0 without timeout, forced cleanup or budget overrun. The fixture's generated
input copy omitted the required table; the production helper already requires
its real authorities. The research owner prepares a fresh exact materialization
case, with no dummy data, fallback or unchanged retry. Full comparison remains
unaccepted.

The fresh case02 adds only the exact production star table. Main independently
checks 34,941 inputs, 1,510 byte-exact copies and unchanged actor/semantic flags
before its one execution. The first Original compiler returns zero; its native
run returns three at `full_raster.c:315`. No later arm runs. Independent negative
collection and main's repeated input/11-product checks retain natural Job0,
no timeout, cleanup or budget overrun.

Read-only parsing of the 573,158,538-byte failed Original prefix establishes
5,434 complete updates, 37,283 RNG calls, 102,786 legacy frame trace events and 5,439
complete PCM jobs including five warmups. Maximum active voices are 14;
49 shots and 15 enemies are observed. This is useful executed-prefix evidence,
not all-capacity, target-heap or cross-mode equivalence. Exactly one failed
read event is present, with no registered failed frame or audio-failure
transition.

The legacy frame-event count excludes some direct-star mapped returns. The
next independent collector also needs a complete per-request PNC witness;
equating all observer requests to legacy tag4 events is not justified. No
guessed delta or inequality substitutes for that missing domain. The original
prefix remains negative, with no complete mapped-request count inferred.

The fixture first performs one explicit invalid-span read, then zeroes pack
capacity for one game update and restores it for three recovery updates. Its
old predicate demands another cold engine read failure. In the actual source,
`pm_resource_view` deliberately uses already validated mapped/used/payload
bounds rather than that mutable capacity field; resident views survive, so
the extra failure has not been exercised. This establishes a fixture coverage
mismatch, without an inferred game/layout/QEMU defect.

The narrowly reviewed next source proposal retains every state/RNG/frame/pixel/
palette/PCM event and all four updates. It would explicitly test production
bounded-reader rejection and restored success/byte equality on a real
nonempty file-backed SD resource, while preserving mapped-view results. A
capacity rejection before `fread` must not be called a card/I/O failure;
cold-engine cache failure remains a separate gap. No counter fabrication,
broader output mask, reduced provider or execution grant is implied. A fresh
exact source/control/capsule review is required.

The first prepared Compact16 guest was withdrawn unrun: its inherited oracle
did not require actual gameplay movement. Its replacement must start Play via
HIDS Enter/release, require real movie/menu/section gameplay state, then observe
advancing ticks, Right-driven ship movement and release. It requires the actual
Full comparison and its own exact source/resource/owner review. No UART ASCII
or direct engine-state injection qualifies. Full-game reset/reconnect and
wider game coverage remain later scopes.

The physical owner has closed the standalone keyboard-screen window and
cleared independent host work. Human-confirmed physical typing is separate
from a retained controlled-key timeout and from this game test. The board now
contains the standalone diagnostic, not the old game image; device authority
stays with its owner.

Firmware rule `be7b7d340cfb8cda501b7ae61a6a295b459fe17c` establishes shared
`configs/testing/qemu.json` ceiling `QEMU_MAX_CONCURRENT=4` across chats. It
counts actual functional/qtest guests, not SDK or native host compilers.
Independent reviewed cases may use available slots with separate owners,
sockets and outputs; acceptance, headroom and capture checks remain required.

After Compact16 collection, all 28 installed QEMU files, both complete ten-file
rollback snapshots, FIFO binary and clean pinned C3 consumer still match the
protected baseline. No runtime installation, implementation merge, push or
physical action occurred in this lane.

## Historical repair preparation and protection

The following paragraphs retain earlier preparation and physical-hold
checkpoints. Current compiler/ABI acceptance, actual comparison failure and
host-window status are stated above; these historical gates are not new
execution grants.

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
