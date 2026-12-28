# Full-game BLE UART2/H4 source preparation

This is a source-only dependency and integration proposal. No configuration,
compiler, SDK mutation, VM, installation, publication or device operation was
started. The qualified minimal-host BLE topic and its binaries/capsules remain
frozen. Full-game/menu acceptance does not follow from its nine guest cases.

The separate branch is `codex/ble-game-qemu`, created at exact dependency
`99433f487f51acf94c5b86b36ad443d5ba2760e5`. The unchanged model authority is
`5bbe63e7b576296ce420e7f15223beaab8ed19fb`, with qualified Xtensa candidate
`<execution fingerprint omitted>`.
QEMU main retains catalog/integration ownership; PowerManga owns firmware,
settings/resources, SDK and all physical operations.

## Exact source and resource selection

The owner's private handoff selects source
`46d29306db6e813d2f7faadc73a61279c5829666`, runtime code
`9d9fbbd4edb6d8e10b1c56a99030b1828df0273a`, atop installed-source baseline
`fdf1de5e394df60f8323868c817f115116d3748c`. Their source/runtime difference is
documentation only. Twenty-nine explicitly selected code/license files were
exported into ignored preparation output and verified byte-equal between the
source and runtime commits. Historical documents, logs, proofs, the private
handoff descriptor and operational paths are excluded.

All fourteen trusted resource inputs, totalling 14,096,466 bytes, were rehashed
and copied byte-for-byte into seven explicit ignored input roles. Nothing was
re-encoded. Copying metadata does not prove that its internal references are
relocatable or that a later build consumes the copies correctly. The fresh,
[sanitized source receipt](validation/ble-game-source-preparation-20261228.json)
records hashes, relative roles, partition CSV and source-order evidence only.

Preserve the selected full-sound QOA/PMFX `PredictiveGuard8` game, SharedPCM,
requested worker stack 6016 bytes, M32 cache with metadata reuse, Compact116,
SP63 `hot-lz4-99-v1`/Compact decoder, original Pixel4 and disabled touch.
FieldBuffer is false; Ble/Persistent/Compatible and the real security/store
policy stay selected. These are source-recipe requirements, not effective
configuration or target-capacity results.

## Minimal diagnostic projection

Prefer an explicitly named external-HCI diagnostic while preserving
`CONFIG_PM_QEMU=n` and the hardware-like game recipe. This is a distinct
diagnostic selection, not a claim of hardware equivalence. The firmware owner
has accepted this route and the following hook scope for source preparation;
none of these new hooks is implemented or qualified by this receipt.

The existing `-Qemu` build wrapper rejects Bluetooth input, the game profile
rejects Ble with `CONFIG_PM_QEMU`, and the BLE component requires an internal
controller. A reversible diagnostic projection must retain those physical
defaults and explicitly validate controller-disabled NimBLE, UART2/H4 at
115200, no RTS/CTS, the named policy and genuine `nimble_port_init()` path.
It must keep the real HID/lifecycle generator, standard store and security
libraries; no successful-controller stubs or fabricated callbacks.

Project components outrank `EXTRA_COMPONENT_DIRS` and SDK components in the
[official IDF build rules](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/build-system.html#multiple-components-with-the-same-name).
Adding an extra directory cannot silently replace the existing project BLE
component. The selected project/port layer and eventual compiler operands
must identify each replacement explicitly, with exact original/generated
hashes and reversal checks. The SDK installation remains untouched.

`CONFIG_PM_QEMU=n` avoids the legacy ASCII/QEMU audit source selection. Future
effective configuration and compilation operands must prove those sources
absent. If another route selects `pm_qemu_{engine,audio,fx}_audit.c`, project
and pin the owner's existing always-on `pm_test_check.h` correction first:
the retained legacy files contain required calls inside `assert`. Neither
NDEBUG equivalence nor audit correctness is inherited from the BLE baseline.

## UART and source-order contract

The immutable `prepare_game_keyboard.py` BLE projection was isolated to its
source transformation functions, without running its CLI or any SDK tool.
Its own exact reversal checks passed. The derived entrypoint order is:

| Derived line | Phase |
| --- | --- |
| 603 | Start UART0 console |
| 609â€“610 | Start BLE owner and synchronously wait in the full menu |
| 616 | Existing SD-maintenance window after successful BLE handoff |
| 618 | Open required storage |
| 646â€“647 | Boot engine, then start audio |
| 666â€“668 | Discard loading edges and publish engine-ready |
| 777 | Poll UART0 during the game loop |

These are source-order facts, not execution observations. Menu wait, SD
maintenance and game polling belong to successive phases of the app task.
The background Bluetooth owner does not read UART0. The generated game poll
dispatches `@BT` frames before the legacy ASCII parser. A future witness must
not infer a competing-reader defect from the untransformed template, send
management frames into the maintenance window, or count loading-time input
as game input.

Use UART0 console at the selected 460800 baud and normal ROM console at115200;
UART2 is the separate115200 H4 link. An owned stdio console, unique VM/QMP
identity, bounded aggregate-only reader and independent actual EOF/child0/
reader-join collection follow the qualified transport pattern. No QMP
`send-key`, legacy ASCII game keys, old `qemu/run.py` smoke oracle or its
320x284 screenshot geometry can substitute for HIDS input/current menu proof.

The genuine menu facade is `pm_ble_game_menu_page` plus
`pm_ble_game_select(generation,index)`: capacity16, page8, no peer pointers
escape the locked snapshot. Parse complete `PMBT LIST`/`DEVICE`/`END`
generations and use `@BT SELECT`/`CONNECT`; preserve LIST_REQUIRED,
STALE_LIST/STALE_VIEW, SCANNING and GAME_BUSY rejection. Never index the
four-entry legacy `mb_host_t.peers` projection to enumerate the full table.
The first scope contains one synthetic peer selected through this generic
HID/generation interface, with no name/VID/PID whitelist. Multi-air/menu
capacity, RSSI ties, delayed reports and scan-generation races remain later
separate fixtures.

## Store, input and storage boundaries

The complete game auto-scans at READY and has no minimal guest's `0`/`r`
fixture commands. A named diagnostic hook may write the same public fixture
through the standard NimBLE peer-store API after host READY and before auto
scan. It must reject unexpected preexisting records, retain genuine lookup,
encryption/bond/policy admission and never erase NVS or manufacture pairing.
Generated local IRKs and post-boot NVS images stay private/ignored.

The minimal guest's BLE-GUEST report counters are not full-game telemetry.
Prove actual report-map/reference discovery and input handoff at the selected
engine merge point, after real engine-ready, using bounded synthetic aggregate
receipts and actual menu/LCD state. Preserve the real decoder, controls and
rendering path. Whitelist stored metadata; never persist passkeys, addresses,
raw HID input, panic registers/stack, entropy or private environments. This
restored-store witness does not prove first-pair SMP, link-layer encryption,
radio interoperability or valid shorter legacy bonds.

UnifiedFlash links hot assets but does not remove the native SD mount/open
path. The default `-Qemu` wrapper would select native SDSPI; the preferred
hardware-like route also keeps native FatFS/SDSPI. The
[official driver](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/sdspi_host.html)
requires SPI bus/device/card initialization. A new source-only32MiB FAT16/VFAT
seed has now been materialized with the immutable builder and sole resource
parser pinned. Its image hash is
`424bfe5ae8c5dc2f1d0531d406f81ed6bd3f29d255c4cbee1d38fd88925a5c1e`;
strict extraction equals the unchanged8,104,900-byte current pack and142
game-only resources. The [SD source receipt](validation/ble-game-sd-source-20261228.json)
binds the exact helper/import/pack and new image. No old card or resource
encoding is used. This validates preboot seed packaging only; no card init,
FatFS mount or gameplay has executed.

The exact guest copy and writable save behavior remain separate bindings.
Do not assume SD independence, use an empty image to bypass storage, or write
to a live/original card. `CONFIG_PM_QEMU=n` keeps the game's SD save directory,
so the future guest needs an owned image copy/overlay even with immutable
resource payloads. The strict sole-game-file reader is a preboot check;
legitimate save-directory creation means it cannot be imposed unchanged on
a post-save disposable card. Preserve and rehash the immutable seed instead.

The selected CSV describes4MiB Flash: NVS offset0x9000/size0x6000, PHY
offset0xf000/size0x1000, factory offset0x10000/size0x3f0000, ending0x400000.
The [IDF partition rules](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/partition-tables.html)
bind table alignment and application placement. A new bootloader/table/app,
actual generated geometry, application capacity and final flasher layout must
be checked independently. Neither the physical app nor minimal guest image
is a replacement for this unbuilt full-game diagnostic artifact.

## Remaining concrete gates

The separately named source projection is now implemented in
`tests/guest/ble-game/prepare.py` and `prepare_app.py`. It exports immutable
code/config/licence inputs, selects the genuine controller-disabled UART2
NimBLE startup and preserves the physical branch through exact reversal.
The diagnostic store uses the standard peer-security count/read/write APIs,
rejects any existing peer record and verifies the known public fixture before
the first queued auto-scan. It neither erases storage nor fabricates host
security state. Engine observations run at the existing merge/query points
in the app thread; their counters describe input polls/edges, not decoded HID
report counts, and no second consuming input read is added.

The [source projection receipt](validation/ble-game-diagnostic-source-20261228.json)
checks all 1,044 selected immutable files, six reversible projections and five
added source files. The unchanged ready605 package/registry check, existing
three-track QOA/cold-pack identity check and engine source generator pass in
the actual relocated export. No music or resource payload was encoded.
The real BLE app preimage remains `1862cccb...`; its named diagnostic
derivative is `199da55d...`. That receipt covers source preparation only;
the separately reviewed SDK result below records the later compilation.

The subsequent [selected-generator closure check](validation/ble-game-generator-closure-20261228.json)
adds exactly the three immutable original resource packs and 32 fixed star
records consumed by the unchanged CompleteSpriteMetadata/DirectStars paths.
All 1,079 inputs match their immutable Git blobs. Actual source-only complete
metadata equals `cfcbd113...`, the original star atlas equals `03eae89a...`,
and the selected SP63 wrapper equals `fd922d03...`. These checks preserve
the ready605 recipe and current cold pack; they do not re-encode music or
replace resource payloads. Earlier incomplete exports remain retained.

The [SDK result](validation/ble-game-sdk-20261228.json) now records actual
[local run identity omitted] compile/link and effective config/source/partition checks. The app is
3,920,864 bytes, leaving 207,904 bytes in the parsed factory partition.
All 51,397 inputs and the complete 31,837-file SDK inventory are unchanged;
the compiler and owner exit zero with natural Job closure. Actual CCDB
selects the sole `199da55d...` diagnostic app and excludes legacy keyboard
and audit operands. The preserved audio-worker defaults set main stack6144;
the audio worker retains its5632+384=6016-byte source/CCDB definition.
[local run identity omitted] was never run. [local run identity omitted] stopped before application compilation because
the verifier incorrectly expected the minimal guest's8192-byte main stack;
its independent read-only diagnosis also corrected a CMakeCache parser.
Both negatives remain retained. No firmware/config/security change was made
to obtain the [local run identity omitted] result. This does not yet qualify full-game runtime.

The [first full-game guest](validation/ble-game-first-guest-20261228.json)
is now collected as a functional negative. It boots normally, completes the
generation-bound one-peer selector and genuine restored-store security,
mounts the disposable SD and renders the introduction after engine handoff.
The query after the first admitted Enter report times out. The exact failing
controller line checks the observation deadline, not process exit: verified
QMP quit succeeds, followed by actual child zero, pipe EOF and reader join.
All 66,548 inputs and SDK inventory remain unchanged, with final Job zero.
The original game false-return cleanup is a candidate explanation for the
observed disconnect; neither its exact cause nor Enter causality is proven.
Game input acceptance remains open.

A separately named, source-only observation mode retains only bounded
original-error source identities and the fixed engine-stop marker. It drops
directory paths, variable format arguments and unknown panic/stack data.
Its [24 source controls](validation/ble-game-observability-source-20261228.json)
include privacy canaries, complete lines, actual pipe EOF/join and an epoch
strictly after first Enter, excluding boot-time default-settings errors.
Diagnostic completion always retains `guestPass=false`; a new exact finite
packet requires independent release before execution, with no SDK rebuild.

The separately released [post-Enter observation](validation/ble-game-stop-observation-20261228.json)
has now completed on the unchanged [local run identity omitted]/provider and fresh copies of the
same pristine images. It observes `tools.c:147 memory_allocation`, then
`shots.c:92 shots_once_init`, followed by the real engine-stop marker.
The exact generated source confirms `malloc()` returned `NULL` for the
shot-buffer allocation and that initializer returned `FALSE`. Both source
files match the earlier pure generation. This establishes the immediate
allocation failure; request size, free heap and fragmentation were not
measured, and Enter causality is not inferred.

The diagnostic control exits as declared: its controller retains exit1 and
`guestPass=false`; the proof worker qualifies only observation completion.
Actual QMP quit/child zero/pipe EOF/reader join succeed without forced cleanup.
All 66,548 inputs and the SDK inventory remain unchanged, with final Job zero.
The original functional negative and every prior SDK/baseline receipt remain
retained. No provider, SDK, firmware feature/security or installed runtime
was changed to hide the failure.

Execution is now **on hold for the root owner's physical BLE keyboard test**.
No owned workload remains. Read-only diagnosis and this focused checkpoint
are preserved; no new SDK/native/VM follows automatically from the result.
After explicit resume, coordinate an exact memory-budget investigation with
the firmware and QEMU main owners, distinguishing available heap from largest
block/request size. Keep the full recipe and security intact. The full-game
HIDS transition/input/release acceptance remains open and needs its own
reviewed finite case after a demonstrated correction.

Old compiler/guest grants and minimal-host acceptance do not release the
new full-game guest. No merge, push, install or physical operation is selected
by this source/SDK checkpoint.
