# Branch catalog

Snapshot: 2026-12-12, after authorized local diagnostic merges and branch cleanup. origin was fetched without pruning on 2026-12-12; no push or remote branch deletion was performed. Upstream refs were not refreshed and may be stale.

The [earlier source-bound assessment](BRANCH_MERGE_REVIEW_20261212.md) is retained as a pre-integration snapshot. The subsequent user-authorized cleanup merges input/SPI diagnostics and removes 11 unnecessary already-included local refs. [Exact merge/deletion receipt](validation/branch-integration-cleanup-20261212.json). Linked worktrees, baselines and unfinished model/RAW/C3 research remain retained.

2026-12-13 local SPI result checkpoint: `cb9651cd7975862db1ea26f7f0b075b488c675ae` records root's one control and one candidate ordinary reset-policy observation, each with three valid windows and natural exit zero. No fatal or snapshot occurs; both earlier control assertions and their cause remain open. Source freezes `8582c1f4e3202c3e70e7a1bba8280ca817e98f3e` / `d7e44c17cdb2b85a785bf45235789d6f73a28a60` preserve a byte-identical worker; all 22/32 input pins match. All three aggregate performance gates remain false in both arms, and unequal returned-menu FX limits causal interpretation. Inspect `git show cb9651cd7975862db1ea26f7f0b075b488c675ae:docs/ESP32_SPI_ORDINARY_RESET_PAIR_RESULT.md`. Recording the result starts no new runtime; no next case, repair, physical/28-ms admission or default promotion follows. Ref inventory/remote freshness remain the 2026-12-12 snapshot; no new branch, fetch, implementation merge or publication.

## Local branches

Local snapshot refreshed 2026-12-15 for the [integration plan](ESP32_INTEGRATION_PLAN_20261215.md).
The remote heads matched the local tracking refs on that date except
upstream/esp-develop, which had advanced to `093b0c343e`.

The 2026-12-20 inventory covers local branches and locally known remote
tracking refs. No remotes were refreshed for the PCF8575, UART or clock design work.

| Branch | Purpose / known status |
| --- | --- |
| `codex/esp32-integration` | Steps 1–5 integrated locally through `df7cf85c6e`. Retains the unrun TCG probe at `fedf025de4`. Experimental SDL changes excluded. |
| `codex/esp32-cycle-design` | Local design only from `44bbe19ef7`. Estimate elapsed time with one or two host workers, preserving the existing fast mode. No timing implementation or calibration. |
| `codex/esp32-cycles` | Active experimental ESP32 cycle timing from `4df3e06021`. Tracks `origin/codex/esp32-cycles`. Includes single-thread and parallel LX6 workers, shared-word ordering and matched measurements. |
| `codex/uart-fast-rx` | Local opt-in UART receive mode from `388818e164`. Firmware-free checks at `274033149e` passed with pacing on and off. Baud pacing stays the default. |
| `codex/cyd-rotation` | Merged into main at `561c8acc10` on 2026-12-15. Retained worktree. Startup LCD rotation keeps the controls upright. All 12 panel and orientation combinations passed 88 firmware-free screen checks. |
| `codex/cyd-square` | Active again from `f57d14e7e7` for ST7789 240×240 reset semantics, DMA, controls and native guest validation. The [earlier panel work](validation/cyd-panels-20261215.md) merged in `2282c6b427`. Its results predate these changes. |
| `codex/c3-isa-profile` | Merged through `968b34cb57` in `df7cf85c6e`. C3 ISA properties are set before realization. C2 and C3 passed boot and reset with and without icount. Retained worktree. |
| `codex/cyd-pdm-dma-start` | Merge-review status: obsolete I2S patch has two conflict regions; adapt its regression to the current DAC integration instead. Retained local branch; integration status not asserted. hw/audio: wait for ESP32 I2S TX before running DMA |
| `codex/flash-write-audit` | Already contained in main by ancestry; no new merge needed. Existing worktree. Correct shared NOR writes and refresh C2 C3 flash caches |
| `codex/fixed-work-clock` | Already contained in main by ancestry; no new merge needed. Completed and merged into main at `5423b2e7438b490d10253cdb7a2079985d6a3f0e`. Fixed-work IRAM guest, before/game/after timing, verified checksums and preserved binaries. Retained task worktree; no emulator model changes or physical hardware. See `docs/FIXED_WORK_CLOCK.md`. |
| `codex/hostfwd-backlog` | Already contained in main by ancestry; no new merge needed. Existing worktree. Preserve DPORT controls and identified CYD PHY fault |
| `codex/hybrid-menu-audio` | DAC and mixer through `8a577b6ae5` merged at `58ccdb5947` after [native regression checks](ESP32_INTEGRATION_PLAN_20261215.md). Retain the later host audio and SDL RAW experiments through `3f743447cc` separately. Menu audio, Windows output and watchdog qualification remain open. |
| `codex/icount-tb-cflags` | C3 prerequisites merged. Generic TCG change `de4544f0bb` held for the dedicated host probe and two-target regression. Retained worktree. |
| `codex/input-diagnosis` | Merged into main at `ce4a8a71fd843b6959ce84340ab41ffd2a487e8c`. Retained worktree and topic ref preserve the frozen published diagnosis `5619b7192efad62141a150de6841061bdee19e82` and local GPL/UART controls. Ten historical firmware-free keyboard checks; no model implementation change. Historical application qualification limits remain explicit. |
| `codex/intro-audio-diagnosis` | Already contained in main by ancestry; no new merge needed. Implemented and merged into main at `ab6c81f4144eb6e0cafa385a77e8a94376f8600f`. Retained task worktree; 71 synthetic DAC checks, stock IDF lifecycle/PCM and 1,845-transfer SDSPI regression pass. Caller pacing is separate. |
| `codex/pcf8574-buttons` | Active local work from `a50c38bcfe` on 2026-12-15. Optional eight-button window on ESP32 I2C0 using the PCF8574 GPIO expander. No remote refresh for this entry. |
| `codex/pcf8575-buttons` | Active local work from `codex/pcf8574-buttons` at `f217d8a4bc`. Add an optional 16-bit PCF8575 on ESP32 I2C0 using the existing CYD button window. |
| `codex/esp32-cache-resume` | Local experiment from the tested PCF model `6a1cf61814` on 2026-12-15. Measure ESP32 flash cache re-enabling and avoid needless translated code invalidation. No remote refresh. |
| `codex/recover-wifi-link-pre-amend` | Merge-review status: superseded by main commit 962cda7a6f; same model/test files with corrected README path, so no merge is needed. Retained historical snapshot. Model graceful external Wi-Fi AP shutdown and recovery |
| `codex/spi-lcd-handoff-diagnosis` | **PAUSED at the human's request, 2026-12-15, before 21:55 Europe/Budapest.** Merged through `994c13a4b1` at `5530a2db95`; later local reports are not integrated. Retained worktree checkpoint `f1c0b34bd4790965087db40cd0327eeb6f2a67cf` preserves `0d28842c21`: controlled SPI2 stale-enable failure and opt-in firmware guard passing the same 12-stop ordering/three windows. This demonstrates a sufficient controlled firmware race, not every historical interleaving or general stability/physical/performance acceptance; all three component performance gates remain false. The [earlier A2 failure](ESP32_SPI_SPRITE_A2_RESULT.md) and all first failures remain intact. Twelve latest recorded actor IDs were absent; owned actors/ports zero, no COM8 access. Ignored plans/raw artifacts are retained, including the uncertified superseded plan as unexecuted for resumption. No new workload, push, model/default change or unfinished-goal completion; explicit human resume required. |
| `fix/c3-irq-browser` | Merged through `5888c94c0c` in `df7cf85c6e`. C3 interrupt arbitration and pending status passed all seven level cases across reset. Retained worktree. |
| `codex/sdspi-latency` | Already contained in main by ancestry; no new merge needed. Implemented opt-in virtual-time SDSPI wire completion and SD read-access latency; merged into main on 2026-12-04; validation worktree retained. |
| `main` | Integration branch. Includes CYD ST7789 square mode, ILI9341 and selectable startup LCD rotation. |

## Remote-tracking refs

| Ref | Purpose recorded by tip / status |
| --- | --- |
| `origin/HEAD` | Symbolic default: `refs/remotes/origin/main`. |
| `origin/codex/esp32-cycles` | Published and server-verified on 2026-12-20 at `d8ed7d58de6009338cf9c45504163bae20528a75`. Experimental ESP32 cycle timing and shared-word tests. This check also confirmed unchanged `origin/main` at `fd2db605f5`. Other entries retain their previous snapshot dates. |
| `origin/codex/input-diagnosis` | Published and verified on 2026-12-05 at `5619b7192efad62141a150de6841061bdee19e82`: diagnosis, independent UART test and explicit incomplete guest-validation checkpoint before coordination pause. |
| `origin/codex/cleanup-small-tv-http-utf8` | Allow UTF-8 JSON in Small TV HTTP test client. Fetched without pruning on 2026-12-12; remote ref retained. |
| `origin/codex/cyd-pdm-dma-start` | hw/audio: wait for ESP32 I2S TX before running DMA. Fetched without pruning on 2026-12-12; remote ref retained. |
| `origin/codex/device-service-profiles` | Document device profile format and migration for agents. Fetched without pruning on 2026-12-12; remote ref retained. |
| `origin/codex/esp32c2-small-tv` | Ignore local RISC-V build and temporary reference checkouts. Fetched without pruning on 2026-12-12; remote ref retained. |
| `origin/codex/esp32c3-oled-audio` | scripts: prefer installed ESP32-C3 QEMU runtime. Fetched without pruning on 2026-12-12; remote ref retained. |
| `origin/codex/esp32c3-qio` | esp32c3: fix SPI read modes and add selectable flash models. Fetched without pruning on 2026-12-12; remote ref retained. |
| `origin/codex/flash-write-audit` | Correct shared NOR writes and refresh C2 C3 flash caches. Fetched without pruning on 2026-12-12; remote ref retained. |
| `origin/codex/hostfwd-backlog` | Preserve DPORT controls and identified CYD PHY fault. Fetched without pruning on 2026-12-12; remote ref retained. |
| `origin/codex/small-tv-ap-clients` | Share the learned guest AP address across virtual clients. Fetched without pruning on 2026-12-12; remote ref retained. |
| `origin/codex/small-tv-apsta` | Keep APSTA Wi-Fi peers independent through the shared radio. Fetched without pruning on 2026-12-12; remote ref retained. |
| `origin/codex/small-tv-wifi-link` | Wait for synchronized guest state after Small TV reset. Fetched without pruning on 2026-12-12; remote ref retained. |
| `origin/codex/spi-lcd-handoff-diagnosis` | Published and directly server-verified on 2026-12-10 at `8359cb19b05236ccc002eabd4af785993d73cb25`: SPI source diagnosis, unchanged candidate/baseline functional pair and frozen Xtensa timing audit. Raw logs/binaries excluded; original failure and calibration limits retained. |
| `origin/main` | Remote integration branch verified at `fd2db605f5` after the 2026-12-15 display update. |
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
