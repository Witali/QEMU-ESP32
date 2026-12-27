# New Bluetooth profile build and regression qualification

The human requests building and testing the new synthetic Bluetooth profiles,
including ESP32, ESP32-C3 and ESP32-S3 regressions, without changing installed
QEMU. This task does not request merging or publishing the new implementation.

## Frozen source and ownership

* Qualified starting source: `ffa22d8a24c6980471614dc76431cd8cf0d0e7a9`.
* Main catalog checkpoint: `6306d247fb6ef509835fde9bf8fc31c2a9c2190e`.
* Implementation/controller source:
  `642099902c74e8847261b297934a675ce8bb3615` in
  `.worktree/bluetooth-device-profiles`, branch
  `codex/bluetooth-device-profiles`.
* Documentation-only topic checkpoint:
  `f885b7034f7067b033ee0279396735946975ccee`.
* The dedicated model lane is the sole compiler/guest launcher. Main owns
  independent source/evidence review, progress reporting and the catalog.
  PowerManga main supplies actual sustained resource compatibility; no physical
  or serial authority is delegated. Functional guests use the existing finite
  notification policy and independent outputs/sockets.

## Gates

- [x] Review official Core HCI/ATT/GATT and HID contracts, typed chardev/QAPI,
  default keyboard preservation and affected shared code. Two scan mismatches
  were independently identified and reproduced before correction.
- [x] Collect strict native old-source controls and all-positive confirmation.
  Native02 matched both declared scan failures in ordinary and NDEBUG modes.
  Native03 passed keyboard 18 groups / 14,401 guards and profile 15 groups /
  5,545 guards in each mode, unchanged 3,360 pins, natural final Job zero.
  The [native record](validation/bt-device-profiles-native-20261227.json) is
  owned by the topic; it will be linked from the final source-bound result.
- [x] Independently review the exact offline Build01 source/archive/script/
  owner and rehash all 15,107 guards. Sustained resource return is delivered
  directly to the sole model launcher, at most four jobs and 3,600 seconds.
- [x] Collect the actual two-target build, five product hashes, complete
  before/after pins and natural child/Job closure. Preserve the first negative;
  any repair or retry uses a distinct frozen proposal and fresh evidence.
- [x] Run both linked unit suites, the unchanged keyboard UART2/QMP controller
  and the new mouse/sensor/data controller on the exact candidate. Include
  typed CLI/QMP/default compatibility, actual scan corrections through UART2,
  Boot order/report IDs, GATT/CCCD/error handling, bounded queues and isolation.
- [x] Run meaningful existing ESP32/C3/S3 model, CPU/reset/IRQ/timer/UART,
  memory/DMA and affected peripheral/audio regressions using candidate binaries.
  Preserve existing oracles, source-bound commands and first failures.
- [x] Independently verify receipts, exact source equality, all required
  positives and any limits. Record the final source/product identities and
  test results without treating synthetic outcomes as radio interoperability.
- [x] Recheck all 28 installed runtime hashes, consumer-pinned FIFO/C3 inputs
  and both previous-runtime backup inventories. Keep candidate products in
  ignored task outputs; commit only focused reviewed documentation.

## Exact compiler capsule

`.worktree/bluetooth-device-profiles/.build/profiles-build01` contains the
immutable source archive, command script, owner and manifest. The source is
the native-positive implementation above, with offline local dependencies.

| Input | SHA256 |
| --- | --- |
| Source archive | `78b6cbab07bc1d3ce6a5402319fc4587d381b45eac7e8a1feb96689c9687d9c2` |
| Manifest | `e131161b45d71588a38e0b879d501054d57957ba6a81184efec692a125e448d3` |
| Owner | `3df54f1fa3937ad4f4e74521b517d6d60dc02e052c0b2839362fd62cfe780c5c` |
| Script | `762a20d95e9495052e23d2f7fadeda505bdbbe7705511b7b39f6e945e4eb87f2` |

Configure is offline, static, Xtensa/RISC-V only, with package version
`bt-profiles-642099902c`. Ninja has exactly five targets: the two system
executables, ESP qtest driver and both Bluetooth unit executables. There is no
install, update, download, SDK or guest step in this compiler capsule.

## Protected inputs and limits

Main's independent pre-task inventory is retained in ignored
`.build/bt-profiles-validation-20261227/protected-before.json`. Installed
`bin`/`share` and the FIFO binary are hashed before any candidate workload.
Previous qualification evidence, branches/worktrees and consumer contracts
remain unchanged. No hardware, host Bluetooth, private input capture or host
audio is used. This qualifies deterministic synthetic fixtures and existing
model behavior, not firmware integration, pairing, cryptography or real radio.

## Completion

The [collected result](BT_DEVICE_PROFILES_QUALIFICATION_RESULT_20261227.md)
records a passing build, all required Bluetooth/profile and existing-model
functional outcomes, source-bound first negatives and unchanged protected
inputs. Main independently checked all five products and 69 final functional
invocations. Source remains `642099902c74e8847261b297934a675ce8bb3615`;
no installed-runtime update or profile implementation integration/publication
is part of this completed build/test task.

## Separate paused BLE keyboard roadmap

The human has requested a [BLE keyboard roadmap](BT_BLE_KEYBOARD_PLAN_20261227.md)
covering LE discovery/address ownership, ATT/GATT HIDS, report handling and
separate SDK/firmware guest gates. Existing public LE sensor/data fixtures are
not HIDS support. This is a plan-only follow-on: implementation/build/guest
work remains paused and the completed qualification above is unchanged.
