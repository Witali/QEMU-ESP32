# Mode-bound full-game shot comparison

The firmware research owner supplies immutable source
`df470c231c08dde29f78b3e00c85edd16de85251`. This lane owns only the isolated
external-HCI SDK and QEMU cases; QEMU main reviews exact cases. Host source
preparation is cleared. No native, SDK or guest case is released by this
document. Installed QEMU and physical firmware remain unchanged.

The implemented selections are header-only `Original`, `Bitfields` and
`Compact16`. Both candidates reorder fields and use one-bit Boolean fields;
`Compact16` also narrows `curve_index` to a signed 16-bit field. The list links
remain pointers. Smaller descriptor and index-link fixtures are not selected
production implementations. Float fields and the 400-slot capacity remain.

| Selection | Xtensa32 slot bytes | 400-slot payload bytes | Evidence |
| --- | ---: | ---: | --- |
| Original | 72 | 28,800 | Retained target ELF |
| Bitfields | 68 expected | 27,200 expected | Source assertions only |
| Compact16 | 64 | 25,600 | Fresh target compile and ELF |

Original and Compact16 now have actual target evidence. Bitfields remains
unmeasured. The payload arithmetic excludes allocator overhead and does not
establish that an allocation will succeed or that gameplay agrees.

## Completed source preparation

[prepare_shots.py](../tests/guest/ble-game/prepare_shots.py) freezes the prior
1,079 source-name authority at the new commit and adds only the required
`shot_storage.py` and `shot_storage_selection.py` modules. It does not broaden
the selection into new research scripts, fixtures, historical documents or
private descriptors. Five existing selected files changed in the new source:
root/profile CMake, the build and rollout wrappers, and the engine generator.
The rollout wrapper is exported source, not an invoked device operation.

Three fresh ignored projects have 1,081 immutable original inputs, the six
reviewed reversible external-HCI/configuration projections and five existing
diagnostic additions. Each root project rejects any shot mode other than
its declared selection. Actual future build arguments must explicitly pass
`-ShotStorage Original`, `Bitfields` or `Compact16` when using the wrapper.
The direct diagnostic `idf.py` interface instead requires the equivalent
explicit `PM_ENGINE_SHOT_STORAGE=<mode>` argument and cache/validator binding;
it must not manufacture a physical wrapper/rollout receipt. A cache cannot be
reused across modes. No previous export or frozen case was modified.

[verify_shot_generation.py](../tests/guest/ble-game/verify_shot_generation.py)
ran only the selected Python source generator with the same packed-required
and metadata-reuse selections. All 92 generated Original files equal the
retained pre-change generation. Each candidate differs at exactly `shots.h`
and `manifest.json`; all generated C implementations remain byte-identical.
All 1,086 selected/projected/added source inputs per mode stayed unchanged.
The 14 selected resource files and immutable SD seed were rehashed unchanged;
no resource was encoded or reduced. The
[source comparison receipt](validation/ble-game-shot-comparison-source-20261228.json)
records the exact identities and evidence limits.

## Collected Compact16 target ABI experiment

The fresh, separately reviewed Compact16 SDK experiment is collected positive.
It compiled and linked the actual full-game controller-disabled UART2 project,
with 1,008 compilation database rows and the exact 92 generated engine files.
All 51,406 before/after inputs and the complete 31,837-file SDK inventory stayed
unchanged; eight actual products were rehashed. SDK/owner terminals are zero,
with natural Job closure and no timeout.

The actual little-endian Xtensa32 ELF contains 22 complete shot definitions
bound to the selected generated header: 64-byte slots, four-byte pointers,
signed two-byte curve index, one-bit Boolean fields and all five Float32
fields. Alignment four is established by the active generated compiler
assertions in the successful fresh consumer build, not by an absent DWARF
alignment attribute. This is new Compact16 ABI evidence; Bitfields remains
unmeasured. The 400-slot payload implied by the compiled type is 25,600 bytes
before allocator overhead. No runtime allocation has been attempted by this
compiler-only experiment.

The complete sound/resource/security recipe is preserved. The application
is 3,920,880 bytes, leaving 207,888 bytes in the unchanged factory partition.
The [target result](validation/ble-game-compact16-sdk-result-20261228.json)
records the evidence scope; full manifests and product identities remain in
the local ignored execution record. This does not qualify runtime memory
availability, production-handler/raster/PCM equivalence or full-game HIDS.
No guest, device operation or installed-QEMU change occurred.

## Collected Compact16 functional measurement

The firmware authority separately allowed one functional measurement before
the pending production comparison. It used the collected Compact16 image,
the unchanged qualified provider, ordinary ROM/raw-MTD boot, disposable
Flash/SD and the real NimBLE/HIDS-to-engine input path. This sequencing
exception did not authorize repair or final-game acceptance.

The measurement is negative. Secure host admission and the actual game
handoff succeeded, but after the first HIDS Enter notification the existing
error sites were `tools.c:147 memory_allocation` and
`shots.c:92 shots_once_init`, followed by the engine stop marker. Gameplay,
ship movement and input release acceptance were not reached. The actual
64-byte ABI remains established; its 400-slot payload is 25,600 bytes before
allocator overhead. The failed call's numeric request and matching-capability
free/largest-block values were not captured, so this result does not identify
total shortage, fragmentation or a specific allocation-lifetime remedy.

The controller's owned QMP quit succeeded. Actual child terminal zero,
console EOF and reader join are recorded without forced cleanup. The owner
closed naturally with terminal one, no timeout and zero remaining Job
processes. All 66,560 input pins and the complete 31,837-file SDK inventory
remained unchanged. The first negative and all unused mutually exclusive
proposals are retained; an identical replay is not authorized.

The [functional measurement record](validation/ble-game-compact16-measurement-20261228.json)
keeps functional failure separate from target ABI acceptance and the still
pending canonical-state/RNG/real-raster/complete-PCM comparison. Full sound,
security, 400 slots, Float32 fields and installed QEMU remain unchanged.

## Gates for a later combined repair

The separate six-arm Full production comparison has subsequently been
independently accepted by QEMU main at result checkpoint
`efdc5ee367bb4fb4a136c3ad0c8b7b3c0c498afa`, using source
`400a2b6c353fc6abc87e3101a3f4358ec044a68e`. The numeric target observation is
also [collected](BT_BLE_GAME_HEAP_OBSERVATION_20261228.md): the 25,600-byte
request saw 20,344 matching free bytes and a 19,456-byte largest block after
return. Functional gameplay remains negative. These successes qualify their
own scopes and must be rebound for any new combined memory candidate.

1. Preserve the accepted real-engine canonical-state/RNG/render/PCM
   comparison and actual signed curve-index/store range proof. QEMU main
   reviews any changed candidate's exact coverage. The retained [local run identity omitted] target spawn
   failed before a compiler child existed; its collector remains invalid.
   A fresh selected all-consumer SDK build may itself supply real target ABI
   proof, so another duplicate target-only compile is not mandatory. Field
   fixtures and byte equality of C source alone do not prove handler or
   rendered-pixel equivalence. Never compare padding/raw pointer bytes.
2. The one separately admitted Compact16 SDK experiment above has collected
   actual target ABI evidence while runtime equivalence remains pending.
   It preserves the full sound/resource/security recipe,
   `PM_QEMU=n`, real disabled-controller NimBLE/UART2, two cores, no PSRAM,
   original float fields, 400 slots and unchanged provider. Bind the mode,
   generated header/manifest, cache, profile identity, CCDB, actual target
   layout, partitions, products and memory map. The generated target guards
   must be active in actual fresh consumers: pointer4/shot64/alignment4 and
   signed curve-index2 for Compact16, with Float32 preserved.
   [verify_shot_abi.py](../tests/guest/ble-game/verify_shot_abi.py) can bind the
   exact header to emitted ELF/DWARF type metadata without executing target
   code. It skips declaration-only forward types, rejects non-declarations
   without complete size metadata and requires little-endian Xtensa32.
   Float32 checks cover angle/velocity and sprite xcoord/ycoord/speed.
   It explicitly does not infer alignment from absent DWARF attributes
   or establish a fresh successful all-consumer build from an ELF alone.
   The [reader source check](validation/ble-game-shot-abi-reader-source-20261228.json)
   uses only the retained Original ELF, not a new candidate ABI. No old
   configured cache or workload authorization transfers.
3. After both positive target collection and the actual declared runtime
   comparison, plus exact guest review, run one initial normal
   ROM/raw-MTD full-game/HIDS witness with disposable Flash/SD. Require real
   engine transition/ticks and receipt-paced press/release observations, the
   declared model delivery count, actual child zero/pipe EOF/reader join,
   complete input guards and natural Job closure. An observation-only
   expected-negative case cannot qualify the functional result.

The shared host setting now permits at most four concurrent QEMU guests
across all chats. This is a ceiling, not four slots per launcher or approval
for an unreviewed case. Each admitted guest needs separate finite ownership,
sockets and outputs; main coordinates the shared count and actual headroom.

The next normal full-game witness explicitly selects `--require-gameplay`.
After the intro transition, it waits for the real main menu and sends one
additional Enter/release through HIDS if the default Play item needs selecting.
It then requires movie/menu/section zero, advancing engine ticks and an
increase in actual ship X during Right input, followed by a fresh released
input observation in the same gameplay state. These are normal engine input
paths from the selected `menu.c`/`pm_engine_platform.c`; no internal state is
written. Exactly four or six notifications are accepted according to the
observed need for that one extra start pulse. Diagnostic-stop mode is mutually
exclusive. The firmware/SDK products remain unchanged.

The [source predicate controls](validation/ble-game-gameplay-oracle-source-20261228.json)
reject menu-only activity, counter-only progress and movement without a new
engine tick. They are source checks, not a guest result. The prior unexecuted
guest proposal remains frozen; the stronger scenario needs its own fresh
source/manifest and the same production-comparison/execution gates.

The retained Original full-game case fails its shot allocation before
gameplay. Preserve that negative; it cannot supply a successful gameplay
pixel reference. A runnable unchanged-logic reference/harness with actual
production rendering/audio is a separately declared correctness scope. Any
missing pixel/PCM coverage remains open. Do not obtain a reference by
inflating emulator RAM, reducing sound/resources/capacity, weakening security
or substituting renderer stubs for actual pixel evidence. The existing
`PM_QEMU=n` project excludes legacy QEMU audit sources; unselected audit
corrections are not imported automatically.
