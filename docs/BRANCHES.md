# Branch catalog

Snapshot: 2026-12-12. Local refs and known remote-tracking refs retained. origin was last refreshed without pruning on 2026-12-10; the diagnostic published ancestor was verified directly then. No fetch or publication accompanies the December12 local follow-up; remote and upstream snapshots may be stale.

Merge-readiness review, 2026-12-12: [source-bound assessment](BRANCH_MERGE_REVIEW_20261212.md). Sixteen of 24 local topic tips are already ancestors of main. Input/SPI diagnostics are the first integration candidates; qualified DAC checkpoint `8a577b6ae5194db4a9f7690673181fc7dc49f51c` is separated from the pending RAW prototype. No branch merge, build, deletion, fetch or publication was performed.

## Local branches

| Branch | Purpose / known status |
| --- | --- |
| `codex/c3-isa-profile` | Merge-review status: depends on C3 IRQ fix; native rebuild and affected-model regression pending. Existing worktree. Fix ESP32-C3 CPU ISA properties before realization |
| `codex/cleanup-small-tv-http-utf8` | Already contained in main by ancestry; no new merge needed. Retained historical branch. Allow UTF-8 JSON in Small TV HTTP test client |
| `codex/cyd-idf6-compat` | Already contained in main by ancestry; no new merge needed. Retained historical branch. Handle classic ESP32 flash dummy phases and input compensation |
| `codex/cyd-pdm-dma-start` | Merge-review status: obsolete I2S patch has two conflict regions; adapt its regression to the current DAC integration instead. Retained local branch; integration status not asserted. hw/audio: wait for ESP32 I2S TX before running DMA |
| `codex/device-service-profiles` | Already contained in main by ancestry; no new merge needed. Retained historical branch. Document device profile format and migration for agents |
| `codex/esp32c2-small-tv` | Already contained in main by ancestry; no new merge needed. Retained historical branch. Ignore local RISC-V build and temporary reference checkouts |
| `codex/esp32c3-oled-audio` | Already contained in main by ancestry; no new merge needed. Retained historical branch. scripts: prefer installed ESP32-C3 QEMU runtime |
| `codex/esp32c3-qio` | Already contained in main by ancestry; no new merge needed. Retained historical branch. esp32c3: fix SPI read modes and add selectable flash models |
| `codex/flash-write-audit` | Already contained in main by ancestry; no new merge needed. Existing worktree. Correct shared NOR writes and refresh C2 C3 flash caches |
| `codex/fixed-work-clock` | Already contained in main by ancestry; no new merge needed. Completed and merged into main at `5423b2e7438b490d10253cdb7a2079985d6a3f0e`. Fixed-work IRAM guest, before/game/after timing, verified checksums and preserved binaries. Retained task worktree; no emulator model changes or physical hardware. See `docs/FIXED_WORK_CLOCK.md`. |
| `codex/hostfwd-backlog` | Already contained in main by ancestry; no new merge needed. Existing worktree. Preserve DPORT controls and identified CYD PHY fault |
| `codex/hybrid-menu-audio` | Active isolated model/audio investigation. Bounded-FIFO/EOF/held-DAC source `204c719d65cdc8892dcbd2143a9d217d89a6c104` is qualified by `8a577b6ae5194db4a9f7690673181fc7dc49f51c` (2026-12-06). Host controls `fb9dfef` / `03a41dd` bind NORMAL EQUALIZER/tenfold gain and RAW format support. Private SDL2.32.10 RAW prototype `3f743447cc54ded240a056f5d2feb95d12ea00c6` (2026-12-08) passes limited no-icount finite/short-drain and repeated stock-IDF controls with unchanged model objects; menu consumer qualification remains pending. QPC pacing correction and unexpected baseline16222 failure are preserved; sleep=on host output and strict Windows one-unit equality still fail. See `docs/ESP32_SDL_RAW_PROTOTYPE.md` in this branch. Earlier binaries/failures are retained. Full-game continuity, original GUI WDT and rasping remain open. No implementation merge, push, installed replacement or global sound-setting change. |
| `codex/icount-tb-cflags` | Merge-review status: contains C3 IRQ and ISA changes; generic TCG fix needs a separate reproducer/regression. Existing worktree. Do not inherit invalidation state in icount TB requests |
| `codex/input-diagnosis` | Diagnosis completed 2026-12-05; published checkpoint `5619b7192efad62141a150de6841061bdee19e82`. Guest GPL row 10 fails a 1,472-byte allocation and the caller ignores initialization failure; all 10 firmware-free UART controls pass. No emulator model change. Coordination paused at the human's request; the owning PowerManga chat continues the guest fix/full-suite qualification separately. Retained report: `git show 5619b7192efad62141a150de6841061bdee19e82:docs/ESP32_MENU_INPUT_DIAGNOSIS.md`. |
| `codex/intro-audio-diagnosis` | Already contained in main by ancestry; no new merge needed. Implemented and merged into main at `ab6c81f4144eb6e0cafa385a77e8a94376f8600f`. Retained task worktree; 71 synthetic DAC checks, stock IDF lifecycle/PCM and 1,845-transfer SDSPI regression pass. Caller pacing is separate. |
| `codex/recover-wifi-link-pre-amend` | Merge-review status: superseded by main commit 962cda7a6f; same model/test files with corrected README path, so no merge is needed. Retained historical snapshot. Model graceful external Wi-Fi AP shutdown and recovery |
| `codex/small-tv-ap-clients` | Already contained in main by ancestry; no new merge needed. Retained historical branch. Share the learned guest AP address across virtual clients |
| `codex/small-tv-apsta` | Already contained in main by ancestry; no new merge needed. Retained historical branch. Keep APSTA Wi-Fi peers independent through the shared radio |
| `codex/small-tv-service-profile` | Already contained in main by ancestry; no new merge needed. Retained historical branch. Allow static Small TV setup screens in offline tests |
| `codex/small-tv-utf8-validation` | Already contained in main by ancestry; no new merge needed. Retained historical branch. Allow UTF-8 JSON in Small TV HTTP test client |
| `codex/small-tv-wifi-link` | Already contained in main by ancestry; no new merge needed. Retained historical branch. Wait for synchronized guest state after Small TV reset |
| `codex/spi-lcd-handoff-diagnosis` | Local December12 HUD replay result `c531d77209c45b9c0488595b0d1f17477e96eccd`, source/pins `fd90f4a2cdfdbaf493792d5a17883622ada88618`: one unchanged application bcd candidate passes all 40/40 original functional checks, strict QMP exit 0, unchanged 28 inputs and equal normalized original single-TCG/fixed3/sleep-off launch in 239.594 host seconds. No fatal snapshot or ownership witness; first HUD failure and original cur_cs causes remain open. Earlier music-off three-scene result `dd66f5481e417e9d46cb706332ea8b7a6ea5bdfd`, finite public LCD A/B/C `d7d85eabf39a4cd77d8e7af34c76ebab87d2af9e` and 427 replay `23ded9c3cc724912834ac7efb34ea2c754f98918` are retained. Functional evidence does not admit realtime, 28-ms output or audio continuity. Published ancestor `8359cb19b05236ccc002eabd4af785993d73cb25` was verified on December10. No model/shared-SDK/application edit, installed/board action, adaptive repeat or new publication. |
| `fix/c3-irq-browser` | Merge-review status: retained level-only IRQ proof; current native/shared-CPU regression required. Existing worktree. Fix ESP32-C3 interrupt arbitration and pending status |
| `codex/sdspi-latency` | Already contained in main by ancestry; no new merge needed. Implemented opt-in virtual-time SDSPI wire completion and SD read-access latency; merged into main on 2026-12-04; validation worktree retained. |
| `main` | Existing worktree. Document combined QEMU main regression results |

## Remote-tracking refs

| Ref | Purpose recorded by tip / status |
| --- | --- |
| `origin/HEAD` | Symbolic default: `refs/remotes/origin/main`. |
| `origin/codex/input-diagnosis` | Published and verified on 2026-12-05 at `5619b7192efad62141a150de6841061bdee19e82`: diagnosis, independent UART test and explicit incomplete guest-validation checkpoint before coordination pause. |
| `origin/codex/cleanup-small-tv-http-utf8` | Allow UTF-8 JSON in Small TV HTTP test client. Tracking snapshot; current remote state not checked. |
| `origin/codex/cyd-pdm-dma-start` | hw/audio: wait for ESP32 I2S TX before running DMA. Tracking snapshot; current remote state not checked. |
| `origin/codex/device-service-profiles` | Document device profile format and migration for agents. Tracking snapshot; current remote state not checked. |
| `origin/codex/esp32c2-small-tv` | Ignore local RISC-V build and temporary reference checkouts. Tracking snapshot; current remote state not checked. |
| `origin/codex/esp32c3-oled-audio` | scripts: prefer installed ESP32-C3 QEMU runtime. Tracking snapshot; current remote state not checked. |
| `origin/codex/esp32c3-qio` | esp32c3: fix SPI read modes and add selectable flash models. Tracking snapshot; current remote state not checked. |
| `origin/codex/flash-write-audit` | Correct shared NOR writes and refresh C2 C3 flash caches. Tracking snapshot; current remote state not checked. |
| `origin/codex/hostfwd-backlog` | Preserve DPORT controls and identified CYD PHY fault. Tracking snapshot; current remote state not checked. |
| `origin/codex/small-tv-ap-clients` | Share the learned guest AP address across virtual clients. Tracking snapshot; current remote state not checked. |
| `origin/codex/small-tv-apsta` | Keep APSTA Wi-Fi peers independent through the shared radio. Tracking snapshot; current remote state not checked. |
| `origin/codex/small-tv-wifi-link` | Wait for synchronized guest state after Small TV reset. Tracking snapshot; current remote state not checked. |
| `origin/codex/spi-lcd-handoff-diagnosis` | Published and directly server-verified on 2026-12-10 at `8359cb19b05236ccc002eabd4af785993d73cb25`: SPI source diagnosis, unchanged candidate/baseline functional pair and frozen Xtensa timing audit. Raw logs/binaries excluded; original failure and calibration limits retained. |
| `origin/main` | Document combined QEMU main regression results. Tracking snapshot; current remote state not checked. |
| `upstream/HEAD` | Symbolic default: `refs/remotes/upstream/esp-develop`. |
| `upstream/bugfix/ci_github` | debug mingw build. Tracking snapshot; current remote state not checked. |
| `upstream/ci/update-actions-node24` | ci: consolidate Jira sync workflows and update to sync-jira-actions@v1. Tracking snapshot; current remote state not checked. |
| `upstream/esp-develop` | hw/riscv: implement ESP32-C6 machine. Tracking snapshot; current remote state not checked. |
| `upstream/esp-develop-based-on-9.2.0` | hw/xtensa: implement ESP32-S3 machine. Tracking snapshot; current remote state not checked. |
| `upstream/esp-develop-based-on-9.2.2` | hw/xtensa: implement ESP32-S3 machine. Tracking snapshot; current remote state not checked. |
| `upstream/fix/ci-windows-mkvenv-file-url` | python: fix msys64 wheel directory specification. Tracking snapshot; current remote state not checked. |
| `upstream/fix/windows-dll-bundling` | util: Move qemu_ftruncate64 from block/file-win32.c to oslib-win32.c. Tracking snapshot; current remote state not checked. |
| `upstream/master` | Update version for v9.2.0 release. Tracking snapshot; current remote state not checked. |
| `upstream/test/github_ci` | ci: fix paths in the checksum file. Tracking snapshot; current remote state not checked. |
