# Paused QEMU work: exact resume checkpoint

The human prioritizes physical Bluetooth keyboard testing. New implementation,
research, builds, native tests and guests are paused. No workload is owned by
the QEMU main/catalog lane; completed bounded transactions remain collected.
Do not launch retries or follow-on work from this checkpoint.

## Completed and preserved

* Published main remains `ffa22d8a24c6980471614dc76431cd8cf0d0e7a9`.
  This task publishes only `codex/qemu-qualification-checkpoint`, containing
  completed documentation/catalog commits plus this resume record; no new
  model implementation, binary, raw log or other branch/ref is selected.
* New profile implementation/controller source
  `642099902c74e8847261b297934a675ce8bb3615` passed the five-target offline
  build and all 69 final functional invocations, including ESP32/C3/S3.
  Strict native keyboard18/profile15 groups also passed in both modes.
  [Result](BT_DEVICE_PROFILES_QUALIFICATION_RESULT_20261227.md) and
  [aggregate](validation/bt-device-profiles-qualification-20261227.json)
  (SHA256 `e9db332a838f05e356f9569211bcd468483de2b22be158a6001358ba9743dd6c`)
  preserve exact source/products/receipts and all first negatives.
* Retained profile documentation tip:
  `d6ba7293aaf068bcefbc821200d52b88f5c09290`.
  Candidate Xtensa SHA256:
  `130907de7a3f80a42baf6db2273085b3f104f5d169a821268652de59d105f14a`.
  Candidate path is `.worktree/bluetooth-device-profiles/.build/profiles-build01/src/build/qemu-system-xtensa.exe`.
* All 28 installed runtime files, both complete old-runtime snapshots,
  qualified FIFO binary and clean C3 consumer source were verified unchanged.
  Neither profile code integration nor runtime promotion was performed.
* Sandbox AF_UNIX WSA10013 and the invalid panel-report declaration are
  retained, classified launcher/contract negatives. Corrected fresh batches
  completed without emulator changes or repetition of completed groups.

## Incomplete independent lanes

* `codex/esp-hid-host-qemu` depends on retained profile tip `d6ba7293aa`.
  Latest reviewed source/test checkpoint is
  `7396fed3b062a7ee490daf03a160b82d9dd0a8b0`; SDP core is from `d120b8a57d`.
  No SDK guest or new full QEMU candidate is qualified. Native01/02 were
  withdrawn without execution. Native03 collected exit0, unchanged pins and
  natural Job0, matching its declared old-source negative controls; that is
  proof of known mismatches, not all-positive HID conformance.
  The HIDBootDevice/VirtualCable/Reconnect implication and Report-only Boot
  behavior require a truthful scoped correction before further qualification.
* `codex/esp8266-bringup` was server-verified at published
  `ce2a8aa17df1d108ee5aad9ff1c3d4b5577a5537`. SPI source `8f5668e269`
  passed 20 C tests/252 SPI transfers and 13 controllers; explicit experimental
  SAR accommodation reaches early SDK application startup. Complete Hello
  World/countdown/restart, yoRadio and existing-model integration remain open.
  Later isolated DPORT work belongs to that lane; consult its own final pause
  receipt rather than infer qualification from a later branch tip.
* The firmware owner's current MiniBoot UART2 integration is separate from
  the official SDK HID-host example. An exact read-only provider/ROM/H4/QMP/
  Boot/credit/reset and ordinary MTD-boot handoff has been delivered. No
  firmware+model integration result is claimed by the model-only matrix.
* Physical board/COM ownership remains with the PowerManga main coordinator.
  No hardware, host Bluetooth, real pairing, private input capture or physical
  security authority is granted to the QEMU lanes.

## Next authorized resume step

Only after the human resumes QEMU work: read current instructions/catalog and
the relevant owner's final clean source/receipt; recheck installed/consumer
pins and actual live workloads. For the current firmware request, first freeze
the firmware owner's explicit synthetic UART2 adapter/image and run its finite
ordinary-boot integration case against exact qualified provider `130907de7a`.
Keep the official SDK SDP/HIDS work separate, preserve security checks and all
negative evidence, and diagnose firmware/launch/settings before model changes.
No old compiler/guest grant is reused; no automatic main push or installation.
