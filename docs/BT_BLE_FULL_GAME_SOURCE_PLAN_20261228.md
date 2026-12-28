# Full-game BLE QEMU source preparation

Status: explicitly resumed **source-only** preparation after the collected
[minimal-host baseline](BT_BLE_KEYBOARD_QUALIFICATION_RESULT_20261227.md).
No new compiler, SDK mutation, VM, device, installation or publication is
released by this plan. The existing provider and nine-case baseline stay frozen.

## Sources and ownership

- QEMU branch `codex/ble-game-qemu`, ordinary same-volume worktree
  `.worktree/ble-game-qemu`, exact base
  `99433f487f51acf94c5b86b36ad443d5ba2760e5`. The model lane owns source/export/
  controller preparation; main owns independent review and catalog.
- Retained provider implementation `5bbe63e7b576296ce420e7f15223beaab8ed19fb`
  and qualified Build07 products are dependencies, not installed replacements.
- Firmware owner proposes UI runtime `9d9fbbd4edb6d8e10b1c56a99030b1828df0273a`,
  documentation/source tip `46d29306db6e813d2f7faadc73a61279c5829666`, on the
  immutable installed-source ancestor `fdf1de5e394df60f8323868c817f115116d3748c`.
  Native UI checks are collected; its separate hardware SDK build has no
  collected outcome in this source handoff. Do not equate these artifacts.
- SDK/tool authority remains the owner's pinned ESP-IDF 6.1.1 contract.
  Main independently verified all 14 provided encoded resource inputs
  (14096466 bytes). The private descriptor, operational paths, historical
  logs and private proofs are excluded from tracked exports. Preserve licenses.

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
   mismatches. Preserve their production defaults. Review a separate diagnostic
   selection and prove reversal of the host-startup/header and configuration
   seams. Keep genuine NimBLE, persistence, policy and HOGP/decoder paths.
2. **Actual selected entrypoint.** Trace `prepare_game_keyboard.py` and generated
   app/profile sources, not the raw `app_main_engine.c` name. PMBT boot-menu wait
   owns UART0 synchronously; its handoff precedes the original three-second
   SD-maintenance/storage stage. The controller must stop management traffic
   through that stage and resume only at a proved game-ready boundary.
3. **Generic menu API.** Use `pm_ble_game_menu_page` and generation-bound select,
   with `@BT STATUS/LIST/SCAN/SELECT n/CONNECT n/DISCONNECT`, complete LIST/END
   generation and one-based IDs. The legacy four-entry `state.peers` projection
   is not the 16-entry menu table. Begin with one synthetic HIDS peer.
4. **No alternate input witness.** Old `qemu/run.py` uses QMP display keys routed
   as UART0 ASCII and old geometry. It cannot prove BLE/game input. Inject only
   through the qualified UART2 HIDS provider; derive current display/viewport
   geometry and genuine game-state observables from the selected source.
5. **SD is a real dependency.** UnifiedFlash hot assets do not remove
   `pm_sdcard_mount`/`fopen` or full-audio data requirements. A frozen virtual
   FAT geometry/file layout and exact existing encoded-pack mapping are still
   needed. No physical-card read or SD-independent boot is assumed.
6. **Selected audit sources only.** `CONFIG_PM_QEMU` also adds the legacy ASCII
   keyboard and engine audit. If this route selects the frozen assert-side-effect
   audits, explicitly project the existing always-on `pm_test_check.h` correction.
   A named hardware-like route with `CONFIG_PM_QEMU=n` is an option for source
   assessment, not a claim that its board/SD paths already work in QEMU.
7. **Explicit public-store fixture.** Bind any synthetic matching prebond setup
   through reviewed genuine SDK store APIs in the diagnostic projection, with
   fresh private images and no real-bond extraction, erase or fake callbacks.
   First pairing/SMP/RF remain separate from this host-admission witness.

## Minimal next integration case

Freeze a fresh project export, exact resources/settings, SDK/tool inputs and
source reversals first. A later separately reviewed finite proposal should boot
ordinary ROM/raw MTD with required virtual SD and full selected resources,
show the actual pregame BLE menu, consume its complete generation-bound list,
select/connect the one synthetic peer, then observe real secure handoff and
BLE-driven menu/game input with bounded aggregate/pixel evidence. Preserve
actual child terminal, console EOF, reader joins and before/after inputs.

Still open: final diagnostic build-route choice, selected entrypoint/SD and
resource-image proof, public-store setup seam, concrete game-ready/input
observables and a frozen build/guest capsule. The firmware owner retains all
COM/device/current-image authority. No source checkpoint starts a workload.
