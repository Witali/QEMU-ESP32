# Espressif upstream integration plan, 27 December 2026

Completed on 27 December 2026. Local main merge
`e57ec974ec836d7e3bb351c532f45c2c742cb838` contains validated topic
`7598e68d9a12c6e604c3778e7bc01dd6604e8baa` and the complete pinned upstream.
The catalog is updated at `cd79b6b1deb7da40f890c42f497217aa8a7ef66b`.
All ten plan items have recorded results; required migration, build,
regression, local integration and handoff work is complete within the
explicit qualification scope. The [final result](UPSTREAM_MIGRATION_RESULT_20261227.md)
and [canonical receipt](validation/upstream-final-20261227.json) bind the
source/binary/test identities, retained negatives and diagnostic limits.
Historical preparation checkpoints below retain their original state.

The human's later scheduling instruction supersedes the historical serialized
VM holds below: independent finite functional QEMU guests may run by exact
notification in separate outputs/sockets. Full rebuilds and host-sensitive
measurements still receive a concrete resource assessment. No physical access
or consumer runtime replacement is delegated.

## Objective and fixed inputs

The human authorizes a complete integration of Espressif's current
`esp-develop`, with official-documentation review and regression tests.
Finish the source integration, corrective adaptations, Windows builds,
regressions and local main integration. Record actual results for every step.
No installed/consumer runtime replacement, push, publication or physical
device access is included.

| Input | Exact identity |
| --- | --- |
| Starting main | `675c876f85ba73e5bec93154ce0d013aa206b4bc` |
| Original fork base and merge base | `40edccac415693c5130f91c01d84176ae6008566`, `esp-develop-9.2.2-20260417` |
| Upstream repository | <https://github.com/espressif/qemu> |
| Pinned upstream | `093b0c343e5457f16ead57d89cf2a75361cf3acf`, `esp-develop`, committed 20 November 2026 |
| Latest release checked 27 December | `esp-develop-9.2.2-20261109`, peeled `7411393a2f61e6f0b05af00276d30780769e0839` |
| Divergence | 321 local / 111 upstream commits from the common base, before patch deduplication |
| Task branch and worktree | `codex/upstream-20261120`, primary-root `.worktree/upstream-20261120` |

Initial static audit verified 25 local branches, 27 tracking refs and 13
clean worktrees. Original upstream identity is corroborated by
`README.d2e.md`, configured remotes and ancestry. The server default differs
from stale local `upstream/esp-develop` (`febae182e1`). Exact upstream objects
were fetched without ref/tag/FETCH_HEAD updates. Preserve old refs and evidence.

## Preservation requirements

* Retain classic ESP32/CYD and C2/C3 board models, both LCD families and
  rotations, expanders, GPIO/UART keyboard routing, modular SPI/I2C sockets,
  local Wi-Fi model and Windows slirp listener/backlog corrections.
* Preserve local classic UART FULL/TOUT acknowledgement semantics, fast RX,
  bounded DAC FIFO/held-output contract, reset isolation, SPI input-delay and
  opt-in SD/cycle timing. Resolve actual overlaps explicitly.
* Preserve the qualified FIFO source `204c719d65cdc8892dcbd2143a9d217d89a6c104`
  and binary `b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf`.
  Read-only hashing confirmed that retained binary during the initial audit.
  Preserve SuperMini source `6d8606eb86593b066d418c6c4cede317ca0722d0` and
  its consumer runtime. Current main is not an automatic replacement for either.
* Keep build/VM products in new ignored task-owned directories; use installed
  tools and local dependencies, without installation or tool updates. Do not
  invoke setup scripts that copy candidates into `bin` or `share`.
* Coordinate exact finite host batches with the PowerManga main owner. The
  available window permits at most four compiler jobs and one VM at a time;
  each batch still requires source/argv/owner/bounds before launch. No physical
  board, serial, radio, pairing, flash or NVS access; no performance inference.

## Execution checklist

- [x] **1. Establish exact baseline.** Inspect instructions, contracts,
  catalog, refs/worktrees, ancestry, upstream server heads/releases and source
  overlaps. Record current immutable inputs above.
- [x] **2. Preserve plan and isolate integration.** Commit this plan on main;
  verify committed/effective `/.worktree/` ignore, create the task worktree on
  its own branch and commit the branch-catalog update on main.
- [x] **3. Map changes to official contracts.** Inventory all 111 upstream
  commits, group platform additions separately from fixes and map substantive
  behavior changes to official documentation. Maintain a review matrix with
  exact commit/path, reference section/page, specified behavior, source
  assessment, test oracle and disposition. Use Espressif TRMs/errata and
  versioned ESP-IDF APIs/headers for hardware/driver contracts, QEMU's official
  API/design documentation for common internals, and official build/dependency
  documentation for portability. Record ambiguous/undocumented behavior and
  do not claim specification agreement from a commit title or release note.
- [x] **4. Integrate pinned upstream history.** Merge the exact upstream SHA
  only in the isolated worktree. Resolve local overlaps by preserving their
  contracts and the documented upstream fixes. Review all resulting changes;
  record every conflict/resolution and semantic adaptation. Keep the existing
  main unchanged until validation passes.
- [x] **5. Add focused regressions and corrections.** Extend meaningful tests
  for changed behavior, with documentation-derived expectations. Use the old
  implementation as a failing control where practical. Cover CPU/reset,
  classic UART FIFO reset plus refill-tail acknowledgement, C3 TIMG divider,
  repeated reads/prescaler/IRQ-clear rate, GDMA EOF/error/reset, raw IRQ status,
  SPI mode/dummy conventions and systimer boundaries. Test each evidenced
  adaptation and retain all initial failures. Document unsupported/ambiguous
  behavior rather than inventing an acceptance oracle.
- [x] **6. Build separate Windows candidates.** Freeze source and commands;
  coordinate bounded offline Xtensa and RISC-V builds with SDL/slirp and
  required FDT. Capture tool/dependency identities, exit status and binary
  hashes. Build relevant unit/qtests. Do not replace an existing executable.
- [x] **7. Run bounded regressions.** Run one owned VM at a time with finite
  deadlines, fresh disposable synthetic inputs/output directories and natural
  shutdown. Cover upstream ESP qtests/new-machine initialization and the
  existing local clock/stall/IRQ/ISA/cycle/LX6, UART/keyboard, DAC/PCM/FIFO/reset,
  SPI/SD, LCD/rotation/expander and network contracts affected by the merge.
  Check the tests in release/NDEBUG form when required operations/assertions
  are relevant. Use identical baselines; add narrower tests when a failure
  isolates a missing contract. No private game/media upload or new physical
  qualification is needed for this source migration.
- [x] **8. Resolve and repeat affected checks.** Diagnose each failure across
  firmware, launch/settings, timing and host layers before assigning an
  emulator cause. Fix supported defects in focused commits, add independent
  regressions and rerun affected suites. A clean text merge is insufficient.
- [x] **9. Integrate validated result locally.** Recheck main ownership/state,
  inspect staged content for sensitive data, commit completed logical changes
  and merge the validated branch into local main. Commit catalog/results
  updates separately. Retain old topic refs/worktrees/binaries and record exact
  source/test/binary identities, remaining limits and rollback reference.
- [x] **10. Complete handoff and goal.** Relay concise evidence to the
  PowerManga coordinator and originating chat. Mark the goal complete only
  after all required migration, tests and local integration are finished.
  Consumer contracts and installed binaries remain explicitly owned by their
  existing projects; updating them is a separate action.

## Initial source findings to resolve

* CCOUNT continuity `08297e1c8e` and stall release `79ab617755` match local
  patches; DPORT status and shared-source OR have semantic local equivalents.
* Classic CPENABLE reset `b3b25021b1` and shared UART RXFIFO_RST `4dcc05c03e`
  require adaptation to local reset/Fifo8 paths. Upstream overflow mode is
  opt-in; local fast RX/default pacing and correct FULL/TOUT latches must stay.
* C3 TIMG fixes `94b0258d35`/`a7b46d7446`/`fa040a3daa` touch another timer model
  than classic ESP32. Review local APB/XTAL properties and the local IRQ-clear
  assignment of the undivided APB rate; reproduce before correcting it.
* C3 GDMA EOF, bus-error and reset changes affect unchanged shared GDMA; test
  them through the actual C3 model. C3 raw source status differs from local EIP.
* Reconcile explicit SPI WB_MODE and dummy rounding with both local flash
  manufacturers and the selected `byte-dummy-cycles` convention.
* Systimer ceiling conversion/period rearm and its 10-us late-alarm deferral
  require distinct specification review. Preserve configurable source rates.
* Generic TLB fix `1bfac25add` has a dual-core S3 IOMMU reproducer; classic
  DPORT/C3 caches use different paths. Preserve generic cross-target coverage.
* BT clock readback on C3/S3 is not HCI/radio/HID implementation. Upstream has
  no changes in the audited range to audio, I2S, I2C, LCD, SD or UI models.
* Preserve pinned Windows slirp fixes while adapting build guards/detection.
  New C5/C6/C61/H2/H4/P4 support requires initialization/build coverage and
  must not silently alter existing chip profiles.

## Results log

2026-12-27: Human authorizes complete migration, official-documentation
comparison and added tests. Active goal created. Source preparation starts;
no build, regression VM, model change or main merge has occurred yet.

2026-12-27 source checkpoint: plan `04d7147ec0` and branch catalog
`579828e4ea` are committed on main. The isolated task branch contains merge
`da27c32aa5` and specification-derived tests/review at
`44ca9a9975755cb447d69503955975d695dc7af1`. Eighteen source conflicts have
been resolved; complete source review and runtime validation remain open.
The candidate keeps documented immediate late-SYSTIMER delivery rather than
the upstream 10-us grace interval, preserves local contracts and adds UART,
C3 raw-status/GDMA/TIMG/SYSTIMER regression coverage. These tests are unrun.

Build01 is prepared from a separate immutable LF export of `44ca9a9975`:
11,722 source/dependency hashes, manifest SHA-256
`ce1441e022f088a6fcc9b5a5d017bb3a73cd87cb78429503a25305bebb07c61e`.
It configures both Windows softmmu targets and the ESP qtest driver offline,
with at most four compiler jobs and a private 3,600-second Job owner. It has
not launched. The coordinator has temporarily held new compiler/QEMU starts
while assessing compatibility with a physical capture in the consumer
project. No device access is delegated to this task. Later source-only
fractional-timer and BT-register tests are outside this first frozen capsule.
Installed/consumer binaries and all previous evidence remain unchanged.

2026-12-27 Build02 preparation: coordinator collected the physical scheduling
boundary and offered a compiler-only window, up to four Ninja jobs. No VM
admission follows. Build01 remains unexecuted. New frozen source is
`3846cbac928df5a7346d0e31ef16d28ab0f0bb99`, including the later BT/TIMG,
SYSTIMER/UART, SHA-224, flash-phase and classic CPENABLE test preparation.
All new tests remain unrun. Natural QMP quit collection was added to the
ESP qtest runner. Complete source review and implementation validation are open.

Build02 is an LF Git archive under task-owned `.build/upstream-build02`.
The unchanged local dependency copies are dtc, keycodemapdb and patched
slirp-win32; downloads and installation are disabled.

| Build02 pin | SHA-256 / value |
| --- | --- |
| Source archive | `4a7c5fa5a98b07453c95ddece811c7ba1d9ac6f60c56510a6139f5f1d45672b0` |
| Input manifest, 11,727 files | `052f5a5d6620c018c7e41dcfc20a6f31095744a1e46734aafc916c85694c1fee` |
| Build script | `5db82c67f4e377a48a0ec352ac3f75d490df2dd6074e754aef9f7c9e53e9c6ed` |
| Suspended-before-Job-assignment owner | `fb06c7855ea71132da4822bd91e71abc3c828930728f47b2c6a3b69bb1c21d19` |
| Whole-transaction bound | 3,600 seconds, at most four compiler jobs, zero emulator launches |

Owner argv is the existing MSYS2 MinGW Python with `-B` and task-local
`owner.py`; it starts the existing MSYS2 bash with `--noprofile --norc` and
task-local `build02.sh`, hidden in a private kill-on-close Windows Job.
The script, from its frozen `src` directory, runs:

```sh
./configure --disable-download --enable-fdt=internal --target-list=xtensa-softmmu,riscv32-softmmu --enable-gcrypt --enable-pixman --enable-sdl --enable-slirp --enable-stack-protector --disable-gtk --disable-tools --disable-docs --disable-plugins --disable-werror --static --without-default-features -Desp_debug=false
ninja -C build -j4 qemu-system-xtensa.exe qemu-system-riscv32.exe tests/qtest/esp/esp-qtest.exe
```

Source export session 88028 collected exit zero. No Build02 compiler process
has started at this checkpoint. Launch awaits the coordinator's exact-batch
acknowledgement; successful builds will not imply a regression pass.

Build02 first negative collected: exact ACKed owner/session 98568 exited 1,
bash PID 1132 exited 1, no timeout, natural final Job count zero. All 11,727
input pins remained unchanged; no executable product exists. Meson failed
before Ninja because the dependency export omitted
`slirp-win32/build-aux/git-version-gen`. Comparison with the retained local
dependencies found this one missing file and no differing files among 485
dependency files. This is a packaging failure, not an emulator regression.
The [canonical negative receipt](validation/upstream-build02-20261227.json)
preserves exact source, input/log/owner/receipt hashes and collection state.
Old capsule/log/receipt remain immutable. No retry follows from that grant.

Build03 preparation, not launched: new exact archive of
`2540fcb91d50adb1deea970746067ea1f84a4656` includes the added C3 MPP test.
All three dependency trees were copied directly from the retained local
sources with exact directory exclusions; `build-aux/git-version-gen` is
included. A read-only Git-ceiling probe verified that dependency version
helpers cannot discover the owning repository. The build script sets that
ceiling and uses `--with-pkgversion=esp-upstream-2540fcb91d` for unambiguous
version output. No emulator implementation was changed after Build02.

| Build03 pin | SHA-256 / value |
| --- | --- |
| Source archive | `18decdd6152ef4cc95db2a6b9ebdef264d40906b7a7b481954e53e1fde85cdd5` |
| Input manifest, 11,729 files | `c0a8314e5e20e5522d1c8a8739a76bc22c316dfe4b89b0a1c622bec61f989c89` |
| Build script | `89539d3ab3dcecfda94013de433f454988f75f71a20b674983616bb5246adbf3` |
| Private Windows Job owner | `0a6d1a7a2bb8d79b4dcc21dc83199b8840736cd450484c631e91a43ce0a5534a` |

Source export session 3526 collected exit zero. Proposed owner argv and
configure/Ninja commands match Build02 with the task-local `upstream-build03`
folder / `build03.sh`, Git ceiling and explicit package version above.
Bounds remain 3,600 seconds, at most four compiler jobs and zero emulator
launches. No installed/consumer runtime or dependency is overwritten. The
consumed Build02 grant does not admit this separate proposal.

Build03 first compiler negative collected: owner/session 16028 and bash PID
18972 exited 1, no timeout, natural final Job count zero; all 11,729 input
pins unchanged. Configure passed both targets and slirp. GCC rejected five
duplicate GigaDevice case labels introduced by automatic merging of already
overlapping QE support. No executable product or runtime result exists.
[Canonical receipt](validation/upstream-build03-20261227.json). Focused fix
`ac4767fe2d` removes only those five labels; existing handlers stay unchanged.

Build04 is prepared from `ac4767fe2dca9a1e09e2c9ce04158de6491b3e0b` with the
current fixed test selection. No further test expansion is planned before
collecting the build and prepared regression results. Source export session
59364 exited zero. Fresh task-owned outputs preserve all failed capsules.
The build uses the same configure flags, package version
`esp-upstream-ac4767fe2d`, task-local Git ceiling and private 3,600-second Job,
with at most four compiler jobs. Ninja adds `-k0` to collect independent
compile failures in one transaction. No emulator launch is included.

| Build04 pin | SHA-256 |
| --- | --- |
| Source archive | `d0e8e3e96887f44c1da5020903f8e3f1fb3559de5785902974eb43cabce80d85` |
| 11,730-file manifest | `5be2cc8672760fdfb41387137590a4444c93ccdc2007e63488cfed2544cf07f6` |
| Script | `0ecc883a126adb527d781ecdf6cd05863c7da9cd6ac0503b3f8f28688b3fac37` |
| Owner | `36bb33aebfc57c9eede54bacabeda1eade9705c845d8d51731d7d633ae245a13` |

The exact owner/script paths use `.build/upstream-build04/owner.py` and
`build04.sh`. This is a separate unexecuted proposal, awaiting its own ACK.

Build04 collected: both Windows emulator links completed at source
`ac4767fe2d`. Xtensa SHA-256 is
`5a935de801b9e901c4cc43f76374530168efba47a825b652dea07808ceaa36af`;
RISC-V32 is `037ae77dd5fa7157e1b9c5ef1f9e2216d03cc88486078f5e43b9b1c992dca238`.
Overall build exit is 1 because only `systimer-test.c` lacked timer/sysbus
type includes. No emulator runtime result exists. Owner/session 32581 and
bash PID 26604 closed with natural final Job count zero, no timeout, and
all 11,730 pins unchanged.
[Canonical receipt](validation/upstream-build04-20261227.json).

Test-only fix `8de25401d05b2115fc0373d3f0b8553772d3d7a2` adds those two
includes. Qtest05 compiles only that file and links a separate ESP driver
under `.build/upstream-qtest05`, using Build04 objects read-only. The exact
expanded commands come from Ninja's compilation database: compilation
changes only source/output/dependency-output paths, and linking changes
only that object and the output executable. Emulator binaries are retained.
The source/old objects/libraries and commands have 15,993 input pins.

| Qtest05 pin | SHA-256 |
| --- | --- |
| Manifest | `8a59ad3275f9ad059090f63505b38cc2475558f57874f8455b6c88fea8066b8d` |
| Exact command JSON | `d015349f71c9947f743ff98c66617e7edb99e8ad6c52d2d441e5d76861b69c7b` |
| Script | `06ff1ed648d2ba293a3079dbb8fac3313b8a008993ac96157efa1467c4ea0e25` |
| Owner | `3f674ff3e329bf38c797aee0554015dac94ce0979e3c9b9e1279b433810cfd60` |

Export/pin session 82937 collected zero. Proposed bound is 300 seconds,
one compiler and one linker sequentially, in the same private assigned-before-
resume Job design. No configure, full rebuild, emulator launch, dependency
change or installation. The separate proposal is unexecuted pending ACK.

Qtest05 collected successfully after ACK: owner and bash PID 17004 exited
zero, no timeout, natural final Job count zero; all 15,993 input pins unchanged.
ESP driver SHA-256 is
`0a6584561d6e14a61e16eff5f7584ae8fdc065cf2e87b9831822753aa15a06a7`.
[Canonical collection](validation/upstream-qtest05-20261227.json).
No compiler or VM is currently active. Later small compiler/link batches of
this reviewed family, at most 300 seconds with one compiler/linker at a time,
are compatible by exact notification until the coordinator announces a tight
window. Full builds and VM batches still require concrete resource assessment.

Smoke01 is frozen and unexecuted, awaiting its separate VM resource ACK. It
uses the two retained Build04 emulators and Qtest05 driver; tests each frozen
ESP qtest inventory item once, then the prepared C3 MPP and classic CPENABLE
controllers. Bounds are 900 seconds total, 84 commands maximum, one VM at a
time, 20 seconds per qtest and 25 per controller; an uncollected child stops
the batch. Headless, host audio disabled, only synthetic input and task-local
QTest/QMP sockets. No compiler, physical device, consumer change or benchmark.
The 16,001-file manifest is
`fdb0e09e16415a686b5426ce59f3f392ac334f3854b36dce3441944460be4bc1`;
worker `d22329fa2f34fa75db471c35fd076fe3617c4c05ddd114460a677b7bacab6a52`;
owner `08f15cc45e9b17ca0aebff9c19603eeb4c664c993388a80025b18aa8914c7395`.
Exact case plan/argv generator are retained in task `.build/upstream-smoke01`.


2026-12-27 final validation checkpoint: Build07 passed both Windows targets
and the ESP C driver at source 97fd0505fa; Build10 compiled only three CLIC
mask corrections and relinked a separate RISC-V binary at source 3ad9186152.
All 43 initial ESP smoke commands pass. Final11's 45 other commands pass;
the preserved S3 host-debug MMIO stale-page diagnostic is distinct from the
firmware path. Guest-core MMIO cases pass 64 and 1024 page switches with two
active TCG cores and natural QMP exits. Both SPI input-delay settings pass 391
checks after the exact helper-pin refresh. Existing classic/CYD and C2/C3
CPU/reset/IRQ/ISA/UART, SPI/SD, current DAC/FIFO/PCM/reset, LCD/expander,
scheduler, 513-opcode/1539-mode-run LX6 and 120 extension controls pass.
Native 16 timing, 10 slirp and 351 DHCP cases plus 905 guards/10000 non-DHCP
packets pass, as does real loopback slirp backend migration. Legacy DAC
payload-only expectations and debug injection remain explicit diagnostic
limits, not silently converted into passes. All selected private owners
collected with unchanged inputs, no outer timeout and final Job zero.
No benchmark or physical/radio qualification follows.

Among 677 local-only paths, 675 remain byte-identical; only two test harnesses
changed. Six final overlap blobs remain identical to starting main. Initial
compiler/fixture/model negatives remain in immutable capsules and commits.
Installed Xtensa 2d9df6b4..., qualified FIFO b9ef6d5f... and clean C3 source
6d8606eb... were rechecked after runtime collection. No consumer contract,
installed binary, shared dependency, old ref or physical device was changed.
The pre-merge main anchor and actual merge/result transaction are recorded
in the final journal entry below once collected.


2026-12-27 completion: pre-merge main anchor
`9e48b5ed0cd4f2594e39b2b79060640291e78edd`; implementation merge
`e57ec974ec836d7e3bb351c532f45c2c742cb838`; focused catalog commit
`cd79b6b1deb7da40f890c42f497217aa8a7ef66b`. Merge was stopped before commit
for inspection: 331 staged paths, zero unresolved conflicts, no sensitive
pattern findings and no installed/consumer paths. Verified upstream/topic
ancestry and code equivalence to validated model source `3ad9186152`.
Differences from the tested topic are main-owned documentation only.
All 27 local branches, 27 tracking refs and 15 worktrees remain retained;
committed/effective `/.worktree/` ignore is preserved. Both protected Xtensa
binary hashes, original clean C3 source and clean tested worktree were
rechecked after merge. No workload is active in this lane.

Concrete source-bound completion handoffs were accepted by the PowerManga
main coordinator and the originating Bluetooth thread. They include exact
sources/binaries, useful fixes, finite collected test results and the explicit
new-platform/debug-injection limits. Consumer contracts remain unchanged;
future runtime promotion or additional physical/model work is separate.
The human-requested ESP8266 lane remains independent. Its outgoing technical
message was blocked by automatic approval review because prior messaging
permission named a different chat; an explicit target-permission question is
pending. No relay/build bypass is authorized by this completed migration.
