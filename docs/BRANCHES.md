# Branch catalog

Snapshot: 2026-12-12, after authorized local diagnostic merges and branch cleanup. origin was fetched without pruning on 2026-12-12; no push or remote branch deletion was performed. Upstream refs were not refreshed and may be stale.

The [earlier source-bound assessment](BRANCH_MERGE_REVIEW_20261212.md) is retained as a pre-integration snapshot. The subsequent user-authorized cleanup merges input/SPI diagnostics and removes 11 unnecessary already-included local refs. [Exact merge/deletion receipt](validation/branch-integration-cleanup-20261212.json). Linked worktrees, baselines and unfinished model/RAW/C3 research remain retained.

2026-12-13 local SPI result checkpoint: `cb9651cd7975862db1ea26f7f0b075b488c675ae` records root's one control and one candidate ordinary reset-policy observation, each with three valid windows and natural exit zero. No fatal or snapshot occurs; both earlier control assertions and their cause remain open. Source freezes `8582c1f4e3202c3e70e7a1bba8280ca817e98f3e` / `d7e44c17cdb2b85a785bf45235789d6f73a28a60` preserve a byte-identical worker; all 22/32 input pins match. All three aggregate performance gates remain false in both arms, and unequal returned-menu FX limits causal interpretation. Inspect `git show cb9651cd7975862db1ea26f7f0b075b488c675ae:docs/ESP32_SPI_ORDINARY_RESET_PAIR_RESULT.md`. Recording the result starts no new runtime; no next case, repair, physical/28-ms admission or default promotion follows. Ref inventory/remote freshness remain the 2026-12-12 snapshot; no new branch, fetch, implementation merge or publication.

## Local branches

Local snapshot refreshed 2026-12-15 for the CYD rotation worktree.
Remote-tracking refs were checked locally only and may be stale.

| Branch | Purpose / known status |
| --- | --- |
| `codex/cyd-rotation` | Merged into main at `561c8acc10` on 2026-12-15. Retained worktree. Startup LCD rotation keeps the controls upright. All 12 panel and orientation combinations passed 88 firmware-free screen checks. |
| `codex/cyd-square` | Merged into local main at `2282c6b427` on 2026-12-15. Retained worktree. Opt-in ST7789 240×240 and ILI9341 320×240 modes preserve the ordinary ST7789 320×240 default. [Firmware-free panel and SPI checks](validation/cyd-panels-20261215.md) passed at `a5628f5fe6`. Guest validation pending. |
| `codex/c3-isa-profile` | Merge-review status: depends on C3 IRQ fix; native rebuild and affected-model regression pending. Existing worktree. Fix ESP32-C3 CPU ISA properties before realization |
| `codex/cyd-pdm-dma-start` | Merge-review status: obsolete I2S patch has two conflict regions; adapt its regression to the current DAC integration instead. Retained local branch; integration status not asserted. hw/audio: wait for ESP32 I2S TX before running DMA |
| `codex/flash-write-audit` | Already contained in main by ancestry; no new merge needed. Existing worktree. Correct shared NOR writes and refresh C2 C3 flash caches |
| `codex/fixed-work-clock` | Already contained in main by ancestry; no new merge needed. Completed and merged into main at `5423b2e7438b490d10253cdb7a2079985d6a3f0e`. Fixed-work IRAM guest, before/game/after timing, verified checksums and preserved binaries. Retained task worktree; no emulator model changes or physical hardware. See `docs/FIXED_WORK_CLOCK.md`. |
| `codex/hostfwd-backlog` | Already contained in main by ancestry; no new merge needed. Existing worktree. Preserve DPORT controls and identified CYD PHY fault |
| `codex/hybrid-menu-audio` | Active isolated model/audio investigation. Bounded-FIFO/EOF/held-DAC source `204c719d65cdc8892dcbd2143a9d217d89a6c104` is qualified by `8a577b6ae5194db4a9f7690673181fc7dc49f51c` (2026-12-06). Host controls `fb9dfef` / `03a41dd` bind NORMAL EQUALIZER/tenfold gain and RAW format support. Private SDL2.32.10 RAW prototype `3f743447cc54ded240a056f5d2feb95d12ea00c6` (2026-12-08) passes limited no-icount finite/short-drain and repeated stock-IDF controls with unchanged model objects; menu consumer qualification remains pending. QPC pacing correction and unexpected baseline16222 failure are preserved; sleep=on host output and strict Windows one-unit equality still fail. See `docs/ESP32_SDL_RAW_PROTOTYPE.md` in this branch. Earlier binaries/failures are retained. Full-game continuity, original GUI WDT and rasping remain open. No implementation merge, push, installed replacement or global sound-setting change. |
| `codex/icount-tb-cflags` | Merge-review status: contains C3 IRQ and ISA changes; generic TCG fix needs a separate reproducer/regression. Existing worktree. Do not inherit invalidation state in icount TB requests |
| `codex/input-diagnosis` | Merged into main at `ce4a8a71fd843b6959ce84340ab41ffd2a487e8c`. Retained worktree and topic ref preserve the frozen published diagnosis `5619b7192efad62141a150de6841061bdee19e82` and local GPL/UART controls. Ten historical firmware-free keyboard checks; no model implementation change. Historical application qualification limits remain explicit. |
| `codex/intro-audio-diagnosis` | Already contained in main by ancestry; no new merge needed. Implemented and merged into main at `ab6c81f4144eb6e0cafa385a77e8a94376f8600f`. Retained task worktree; 71 synthetic DAC checks, stock IDF lifecycle/PCM and 1,845-transfer SDSPI regression pass. Caller pacing is separate. |
| `codex/recover-wifi-link-pre-amend` | Merge-review status: superseded by main commit 962cda7a6f; same model/test files with corrected README path, so no merge is needed. Retained historical snapshot. Model graceful external Wi-Fi AP shutdown and recovery |
| `codex/spi-lcd-handoff-diagnosis` | Diagnostic history through `c531d77209c45b9c0488595b0d1f17477e96eccd` is merged into main at `cdb9dc7307c27888db38a3b0ad3ebb965aa2ea20`. Later local follow-ups are not integrated: `574ace4` MTTCG/DAC audit; `8dc80b0`/`4be01c2` exact-CALL8 adapter/18 pure contracts; `ec4b1d8` one unchanged Z1 non-reproduction (original 40/40, strict zero, no fault witness), qualified by page-wide one-instruction TBs on both CPUs. `1bd0399` audits reset-to-shutdown/pause; `73a4e0f`/`66c4d4e` prepare its host-only observer and one 20/20 pure transaction. Current checkpoint `1f1eebedbc9e23e25ce8760716b37ab47cf74801` preserves one actual no-GDB reset-policy non-reproduction: original 40/40, strict zero, 22 unchanged pins, no fatal/shutdown interception/capture-path exercise or ownership proof; all four actors verified absent. Latest explicit human target is powermanga-hybrid for the actual game; modules/separate apps serve isolated algorithm tests. This supersedes the short-lived sd-modular interpretation in `c511359`; the hot99 result is directly relevant but exact-image functional only, with no later-build/stability/timing admission. Lane stopped pending another explicit grant; old failures/source limits and open cur_cs/playback gates remain. No model/SDK/firmware/default/board change, new code merge or publication. |
| `fix/c3-irq-browser` | Merge-review status: retained level-only IRQ proof; current native/shared-CPU regression required. Existing worktree. Fix ESP32-C3 interrupt arbitration and pending status |
| `codex/sdspi-latency` | Already contained in main by ancestry; no new merge needed. Implemented opt-in virtual-time SDSPI wire completion and SD read-access latency; merged into main on 2026-12-04; validation worktree retained. |
| `main` | Integration branch. Includes CYD ST7789 square mode, ILI9341 and selectable startup LCD rotation. |

## Remote-tracking refs

| Ref | Purpose recorded by tip / status |
| --- | --- |
| `origin/HEAD` | Symbolic default: `refs/remotes/origin/main`. |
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
| `origin/main` | Remote integration branch. Verified at `e0f979639a` before the 2026-12-15 display update. Other remote refs were not refreshed. |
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
