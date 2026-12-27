# Bluetooth model qualification and conditional integration

The human requests testing the optional Bluetooth keyboard model and ESP32,
ESP32-C3 and ESP32-S3 regressions, then merging/pushing main only if the
required checks pass. The installed QEMU must not change.

## Fixed starting state and ownership

* Main: `a003b63f0b423e0dac42f235aa915baebb9b91db` (clean).
* Model branch: `codex/bluetooth-keyboard-h4`, initial source
  `a62f9d78758573003b223a1f251697f9f8a8bd5c`, base `632760d825ab`.
* Main owns qualification/integration/publication. The dedicated model chat
  owns core corrections and native unit controls; it is the sole native
  launcher. Main owns the QEMU wrapper integration test and candidate builds.
  Source edits and launches are coordinated; no duplicate workload.
* Installation baseline: all 28 `bin`/`share` hashes saved under ignored
  `.build/bluetooth-qualification-20261227/protected-before.json`. Preserve
  both complete previous-runtime backups and qualified FIFO/C3 consumers.

## Required finite gates

- [x] Inspect instructions, actual branch/worktree/status and exact change
  scope. The initial eight-file change adds isolated core/backend, QAPI
  registration, Meson wiring, tests and documentation; no machine/CPU/UART
  implementation changes. Recheck this scope at final freeze.
- [x] Review official Core6.0 H4/HCI/L2CAP and HID1.1.2 contracts and current
  QEMU chardev/QOM/reset/migration interfaces. Prove suspected mismatches
  before fixes; retain old failing controls. Synthetic controller outcomes
  are not real radio, pairing or cryptographic interoperability.
- [x] Run strict standalone C11 core tests with and without NDEBUG. Add
  meaningful controls for any confirmed edge; compile/test actual source.
  Preserve Native01's MSYS sandbox initialization failure as launcher evidence.
- [x] Freeze and coordinate one offline Windows Xtensa/RISC-V candidate build,
  at most four compiler jobs and 3600 seconds, in fresh ignored task outputs.
  Build the actual QEMU backend/QAPI and native unit test; no install/download.
- [x] Exercise the actual optional backend with QMP and classic UART2:
  framing/credits, Boot ordering, press/release/modifiers, reset/disconnect,
  malformed/negative admission, backpressure and independent instances.
  Verify default absence, QOM errors/lifecycle and logging/migration limits.
- [x] Run candidate ESP32/C3/S3 C qtests plus affected reset/clock/UART/IRQ,
  classic peripheral and audio/keyboard regressions using task-local outputs
  and disabled host audio. Preserve oracles and all first failures. No physical
  devices, private input, consumer firmware edits or host-speed inference.
- [x] Record exact source/binary/command/receipt identities, fixes, official
  references and finite qualification limits. Check all required results.
- [x] Fulfil the conditional main-integration gate only after all required
  checks pass: merge the exact tested topic, inspect the merge and update the
  catalog. Publication is limited to reviewed main after protected-runtime and
  full outgoing-history checks. Independently bind the final local/server tips
  and clean state in the task's publication receipt.

## Initial review notes

Official references are linked in `docs/BT_KEYBOARD_TEST.md`; QEMU's local
chardev and QMP source/docs are the version-bound API authority.
Core6.0 7.3.40 permits zero Host Completed handles and requires ignoring the
command without an active connection/local-loopback. Core7.3.39 requires
ignoring the synchronous packet-length field when synchronous buffers are
zero. These are independent contracts to test, not assumptions from titles.
The partial Boot-ACK/disconnect suspicion is unproven because output admission
already checks the active link and configured control channel; do not alter
the emulator without a failing trace. GET_REPORT behavior requires its own
official HID review and held-key control.

Functional guests may run by notification in isolated outputs/sockets.
Sustained compiler batches receive an exact resource assessment. Each private
Job must collect actual child terminals, unchanged pins and final active zero.
No frozen capsule is overwritten or retried under a consumed grant.

## Collected qualification

The [result](BT_KEYBOARD_QUALIFICATION_RESULT_20261227.md) and its linked JSON
record complete all source/build/backend/regression gates at topic
`314d9f450cca44c8fd492b68608f036f23546c6c`. No unresolved negative remains.
Installed and consumer-pinned runtimes match their pre-task identities.
Main merge `7ef45aa164bd325b4f09ab51d143d40d4f485794` contains the exact
qualified topic. The branch catalog is the source-controlled pre-publication
record; `.build/bluetooth-qualification-20261227/publication.json` retains the
independently checked final local/server identities after the authorized push.
