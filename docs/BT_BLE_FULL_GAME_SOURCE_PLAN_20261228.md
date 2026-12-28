# Full-game BLE QEMU source preparation

Current status: Original and Compact16 SDKs are independently collected;
Compact16's 64-byte target slot and 3,200-byte pool payload reduction are
established. After the omitted star include is corrected, the production
comparison compiles and executes 5,434 Original updates, then fails a legacy
cold-read coverage predicate. No candidate equivalence or gameplay acceptance
follows. Its owner prepares a narrowly labeled reader/mapped-view witness
correction under the unchanged full production recipe. The physical host-work hold
has ended. A stronger initial HIDS game-movement case remains unreleased.
The [current result](BT_BLE_FULL_GAME_RESULT_20261228.md) supersedes the older
preparation checkpoints below and records the shared four-guest ceiling.
The [keyboard model review](BT_BLE_KEYBOARD_MODEL_REVIEW_20261228.md) describes
the actual qualified controller/guest route and its limitations.

Historical source preparation: explicit next-stage preparation after the collected
[minimal-host baseline](BT_BLE_KEYBOARD_QUALIFICATION_RESULT_20261227.md).
Source/image checkpoint `e7afc3f0a48961ad9eb15d9836a0d1c75a0502ed` is reviewed.
The owner has subsequently authorized one conditional SDK build and one initial
guest under the limits below; exact source/capsule review is still required.
No workload is released by this document. The provider and nine-case baseline
stay frozen; installation, publication and physical actions remain excluded.

## Sources and ownership

- QEMU branch `codex/ble-game-qemu`, ordinary same-volume worktree
  `.worktree/ble-game-qemu`, exact base
  `99433f487f51acf94c5b86b36ad443d5ba2760e5`. The model lane owns source/export/
  controller preparation and is the sole launcher; main owns independent
  source/resource review, result consolidation and catalog.
- Retained provider implementation `5bbe63e7b576296ce420e7f15223beaab8ed19fb`
  and qualified Build07 products are dependencies, not installed replacements.
- Firmware owner proposes UI runtime `9d9fbbd4edb6d8e10b1c56a99030b1828df0273a`,
  documentation/source tip `46d29306db6e813d2f7faadc73a61279c5829666`, on the
  immutable firmware ancestor `fdf1de5e394df60f8323868c817f115116d3748c`.
  Native UI checks and the owner's separate internal-controller hardware SDK
  build are collected. That hardware image is not the unbuilt external-HCI
  diagnostic image.
- SDK/tool authority remains the owner's pinned ESP-IDF 6.1.1 contract.
  Main independently verified all 14 provided encoded resource inputs
  (14096466 bytes). The private descriptor, operational paths, historical
  logs and private proofs are excluded from tracked exports. Preserve licenses.

Main also independently compared 29 selected Git blobs at both firmware
commits with the ignored export. The retained pure BLE generator passes its
exact reversal; regenerated app bytes match SHA256
`1862cccb9ba2eb5d05229bfa661be9a12acdd492dab2ce03bfeb2af4254c51fc`.
These are source facts, not a compiler or runtime outcome.

## Required production selections

Keep the handed-off ready605/SP63 hot-lz4-99-v1 data, Qoa music,
PredictiveGuard8 effects, SharedPCM, total audio stack 6016, M32 fonts,
Compact116/metadata reuse and Pixel4Original. Touch and FieldBuffer are off;
BLE/Persistent/Compatible is explicit. Reuse the existing encoded inputs;
this task does not re-encode resources or substitute a reduced game/audio set.

The declared board Flash is 4 MiB. Source CSV specifies NVS `0x9000+0x6000`,
PHY `0xf000+0x1000`, factory `0x10000+0x3f0000`. Actual application capacity,
segment placement and merged image must be derived from new products later.
UART0 changes from ROM 115200 to application 460800; external HCI UART2 is
explicit 115200 without RTS/CTS.

## Source contracts before a workload

1. **Named reversible external-controller projection.** The existing build
   wrapper, fixed-game profile and BLE component reject QEMU/internal-controller
   mismatches. The reviewed source route is a separately named diagnostic with
   `CONFIG_PM_QEMU=n` and controller-disabled UART2. Preserve production defaults
   and prove reversal of the host-startup/header and configuration seams. Keep
   genuine NimBLE, persistence, policy and HOGP/decoder paths. Project component
   selection must be explicit; an extra same-name component directory alone
   does not replace the existing project component.
2. **Actual selected entrypoint.** Trace `prepare_game_keyboard.py` and generated
   app/profile sources, not the raw `app_main_engine.c` name. PMBT boot-menu wait
   owns UART0 synchronously; its handoff precedes the original three-second
   SD-maintenance/storage stage. Independent generation confirms BLE wait at
   lines 609–610, maintenance/storage at 616–618, engine/audio at 646–647,
   input-edge clearing/engine-ready at 666–668 and game polling at 777. The
   controller must stop management traffic through loading and resume only at
   an observed game-ready boundary.
3. **Generic menu API.** Use `pm_ble_game_menu_page` and generation-bound select,
   with `@BT STATUS/LIST/SCAN/SELECT n/CONNECT n/DISCONNECT`, complete LIST/END
   generation and one-based IDs. The legacy four-entry `state.peers` projection
   is not the 16-entry menu table. Begin with one synthetic HIDS peer.
4. **No alternate input witness.** Old `qemu/run.py` uses QMP display keys routed
   as UART0 ASCII and old geometry. It cannot prove BLE/game input. Inject only
   through the qualified UART2 HIDS provider; derive current display/viewport
   geometry and genuine game-state observables from the selected source.
5. **SD is a real dependency.** UnifiedFlash hot assets do not remove
   `pm_sdcard_mount`/`fopen` or full-audio data requirements. A fresh 32 MiB
   FAT16/VFAT seed was materialized with the unchanged source helper/import;
   main independently checked both Git inputs and strict extraction of its
   sole `sd-assets-compressed.pmpk`. All 8,104,900 bytes equal the selected cold
   pack (142 game resources), without re-encoding. Image SHA256:
   `424bfe5ae8c5dc2f1d0531d406f81ed6bd3f29d255c4cbee1d38fd88925a5c1e`.
   The older public card contains a different pack and is excluded. Native
   mounting keeps formatting disabled. Future saves under
   `/sd/powermanga-save` require a disposable copy/overlay; the sole-file strict
   reader checks the pristine seed, not a card after expected save creation.
6. **Selected audit sources only.** `CONFIG_PM_QEMU` also adds the legacy ASCII
   keyboard and engine audit. If this route selects the frozen assert-side-effect
   audits, explicitly project the existing always-on `pm_test_check.h` correction
   from owner commit `f2092482223ff7b772f775dc8a614eeec062c81e`. The chosen
   `CONFIG_PM_QEMU=n` route must prove those audit/ASCII operands absent. Native
   ST7789/SPI2, SD/SPI3 and DAC/I2S interface alignment is source evidence;
   full-game board/peripheral execution still needs a real guest.
7. **Explicit public-store fixture.** Bind any synthetic matching prebond setup
   through reviewed genuine SDK store APIs in the diagnostic projection, with
   fresh private images and no real-bond extraction, erase or fake callbacks.
   The owner has accepted a named host-safe peer-store hook before automatic
   scan and bounded engine-thread aggregate receipts for source preparation.
   Exact hook code/reversal remains to be reviewed; preserve genuine return
   handling, encrypted/bonded admission and no unexpected existing records.
   First pairing/SMP/RF remain separate from this host-admission witness.

## Minimal next integration case

Freeze a fresh project export, exact resources/settings, SDK/tool inputs and
source reversals first. The newly authorized SDK proposal has at most two top
jobs/one nested job, no bytecode, SDK-child timeout 600 seconds, controller 900
seconds and private assigned owner 960 seconds. Require effective configuration,
selected/excluded source operands, original-input guards, real products and
partition fit; retain the first negative without an implicit retry.

After actual positive collection, one separately reviewed initial guest may boot
ordinary ROM/raw MTD with required virtual SD and full selected resources,
show the actual pregame BLE menu, consume its complete generation-bound list,
select/connect the one synthetic peer, then observe real secure handoff and
BLE-driven menu/game input with bounded aggregate/pixel evidence. Preserve
actual child terminal, console EOF, reader joins and before/after inputs.
This extension does not release broader runs, provider/vendor/security changes
or physical actions. A changed scope or unresolved source/capacity issue needs
its concrete diagnosis and proposal, preserving the original result.

These source/configuration/resource gates are now implemented and SDK03 is
collected positive. Guest01 reached the secure menu and native loading prefix,
but failed its first Enter observation. The separately collected Observe02
identifies a failed shot-buffer allocation. Existing compiled types bind that
request to 28,800 bytes; free heap and fragmentation remain unmeasured. The
[result](BT_BLE_FULL_GAME_RESULT_20261228.md) preserves the actual evidence and
negative scope.

The human now requests testing source
`df470c231c08dde29f78b3e00c85edd16de85251`, preserving original logic/pixels,
full sound, capacity, resources and security. The firmware owner explicitly
cleared the physical timing hold for host work; device authority is unchanged.
Research owns fresh native/actual-target ABI and production canonical-state,
RNG, render and PCM comparison preparation. The sole QEMU lane owns new narrow
mode-aware exports and SDK/VM proposals; main independently reviews each exact
case. Original/Bitfields/Compact16 are the only selected implementations, with
72/68/64-byte target expectations still unmeasured.

Source exporter `3fb33fd9e68949c224246773d6d44eb6bc6f0c46` now has an
independent source-only pass: all 92 Original generated files match the old
reference, candidate changes are limited to header/manifest, and resource/SD
inputs are unchanged. Native02 then completed four host children with 231,985
checks per ordinary/NDEBUG run, but its first target spawn raised `OSError`
before a PID. No target ABI was measured and the original collector remains
invalid. Preserve that failed case; a future fresh diagnostic must retain safe
spawn-error metadata and truthful attempted/created process accounting.

The human has returned for physical testing, so all new optional native/SDK/VM
starts are held again; source-only work may continue. After explicit window
clearance, prove ranges and meaningful ordinary/NDEBUG production canonical,
render and PCM equivalence for the declared coverage. One fresh full-recipe
Compact16 SDK proposal may establish its real target ABI during actual
all-consumer compilation: exact selected header/manifest, active size/alignment/
field-width guards, direct-IDF mode/cache/identity and fresh objects must agree.
This avoids requiring a duplicate target-only compile, without claiming any
Bitfields ABI proof or relabeling native02. Review the SDK proposal,
actual products/configuration and host load; only after positive collection may
one separately reviewed initial full-game/HIDS guest proceed. A failing Original
cannot be a positive gameplay pixel oracle; any alternate playable correctness
reference needs a separately declared real-render/audio scope. No case is
released by this source plan or an old consumed grant. Acceptance still requires
actual menu/engine transitions and BLE-driven press/release or movement after
loading. The installed QEMU and original evidence remain unchanged.
