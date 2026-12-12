# Branch merge review, 12 December 2026

Follow-up, 12 December 2026: the user subsequently authorized integration. Both diagnostic branches below are now merged; eleven unnecessary already-contained local refs were deleted. See the [exact cleanup receipt](validation/branch-integration-cleanup-20261212.json) and [current catalog](BRANCHES.md). The assessment and ref snapshot below preserve their earlier reviewed state.

Assessed main: `5661372b78291344079eb3f04040019946883758`.
Scope: all 25 local heads (main plus 24 topic branches) and 25 known
remote-tracking refs, including two symbolic HEADs. No fetch was performed;
origin observations were last refreshed on 10 December and upstream may be older.
The machine-readable [snapshot](validation/branch-merge-review-20261212.json)
pins every ref and the ancestry/patch-equivalence results.

This review reads source, retained validation and Git history. It runs an
in-memory three-way text merge for each of the eight divergent local branches;
it does not update refs, the index or any source worktree during that check.
No compiler, emulator, device test, branch merge or publication was performed.
Conflict-free text merging is not evidence of runtime correctness.

## Recommended integration order

| Change | Recommendation and evidence |
| --- | --- |
| `codex/input-diagnosis`, tip `5619b7192efad62141a150de6841061bdee19e82` | First merge candidate: three commits add a firmware-free keyboard/UART test and dated diagnosis/receipt; no emulator model changes. Retained validation passes ten key cases. Text merge has no conflict. Application allocation fixes remain owned by the application; historical incomplete controls stay incomplete. |
| `codex/spi-lcd-handoff-diagnosis`, tip `dd66f5481e417e9d46cb706332ea8b7a6ea5bdfd` | First merge candidate: twelve commits add diagnosis, source-bound receipts, host observers and an isolated test firmware fixture; no production model/default changes. Evidence includes two original 40/40 functional controls, finite single-owner A/B/C, and one valid three-scene music-off observation. All are bounded non-reproductions; the original SPI failures remain open. Ten new adapter contracts and 25 fixture contracts are recorded. Text merge has no conflict. |
| DAC/mixer part of `codex/hybrid-menu-audio`, through `8a577b6ae5194db4a9f7690673181fc7dc49f51c` | Preferred next model integration candidate, after a fresh integration build/regression. These first nine commits contain the unsigned PCM endpoint fix, DPORT I2S reset, bounded FIFO/EOF/held-code model, tests and qualification. This checkpoint excludes all later SDL RAW changes. Text merge has no conflict. |

The DAC checkpoint contains implementation commits
`f2f77a384c4360ce4dcf6be1eff03eb9c66bafcf`,
`b39c822c54a3552772223e19cf616cdf9d5db042`, and
`204c719d65cdc8892dcbd2143a9d217d89a6c104`. Its qualification binds executable
`b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf`:
178 FIFO/timeline checks, 54 PCM checks, 19 reset checks, 89 DAC checks,
274 IDF MMIO checks, 1,845 SDSPI transfers, exact 15,120 fresh stock-driver
conversions in fixed/host-paced clocks, and fixed/no-icount guest warm restart.
That was an eight-object incremental build with 693 verified link inputs,
not a new complete build of merged main. Physical FIFO timing, all-game audio,
the original GUI watchdog and perceived rasping are separate open gates.
Inspect the exact evidence with:

```text
git show 8a577b6ae5194db4a9f7690673181fc7dc49f51c:docs/ESP32_DAC_FIFO_TIMING.md
git show 8a577b6ae5194db4a9f7690673181fc7dc49f51c:docs/validation/dac-fifo-timing-20261206.json
```

## Retain until additional validation

| Branch/change | What prevents recommending a whole-branch merge now |
| --- | --- |
| Full `codex/hybrid-menu-audio`, tip `3f743447cc54ded240a056f5d2feb95d12ea00c6` | Seventeen commits mix qualified model work with a private SDL 2.32.10 RAW prototype, host effects research and callback buffering changes. The third RAW candidate has limited passing controls, but sleep-on output still has 1,547 active-source cleared frames; strict Windows one-unit equality fails and actual menu qualification remains pending in its report. Keep RAW opt-in research separate from the DAC checkpoint. |
| `fix/c3-irq-browser`, tip `5888c94c0c7b67a942faad28f24ab67dcc48810a` | Useful C3 IRQ-priority/pending fix with seven level-triggered cases passing before and after reset in retained evidence. Edge-trigger behavior and normal firmware/audio remain unverified. It also changes the shared Espressif RISC-V CPU callback/state layout. A current native build and C3 plus other affected RISC-V model regressions are needed. |
| `codex/c3-isa-profile`, tip `968b34cb577d9643125e0410ba86c9184e2c0756` | Includes the IRQ branch plus board-specific ISA selection. Its commit explicitly records equivalent WASM gates and a pending native rebuild. Integrate as a dependent C3 change after the same native validation, not as an independent fix assumed already tested on main. |
| `codex/icount-tb-cflags`, tip `de4544f0bbba9a36c07ed9dff6a1dfeb736b2cfd` | Includes both C3 changes plus a generic `accel/tcg/cpu-exec.c` fix that removes `CF_INVALID` from the next translation-block request. No dedicated source-bound regression was found for that final commit. It affects more than C3 and needs its own reproducer and fixed-icount regressions; it should not be bundled into an otherwise narrow C3 merge. |

The dependency chain is:

```text
5888c94c0c (C3 IRQ) -> 968b34cb57 (C3 ISA) -> de4544f0bb (generic TCG icount)
```

All three have conflict-free text merges at this snapshot. They are not three
independent implementations to apply repeatedly. Old C3 fixture linker errors
and level-only/physical limits remain explicit in the retained README/receipt.

## Do not merge the old branches as-is

| Branch | Reason |
| --- | --- |
| `codex/cyd-pdm-dma-start`, tip `82c3e11c1ce258adf0076ae92f1eb2404e480371` | Old one-commit I2S DMA/TX-start change conflicts with current main in two text regions. Main's DAC was subsequently rewritten, and the preferred bounded-FIFO checkpoint rewrites it further. Port/adapt its armed-before-TX regression to that integration rather than merge the obsolete source patch. |
| `codex/recover-wifi-link-pre-amend`, tip `158b65e28a4173091a09c16b5df91ccb7a664ff3` | Superseded snapshot. Main contains amended `962cda7a6f`; comparing those two tips shows identical model/test files and only a two-line README QOM-path correction (`/machine/wifi`). A historical merge produces twelve text conflict regions against later Wi-Fi work and adds no new implementation. Keep as history. |

## Sixteen topic branches already contained in main

Each of these tips is an actual ancestor of assessed main, not merely a branch
name suggesting completion. None needs another merge. This review does not
delete branches or worktrees.

| Branch | Retained tip |
| --- | --- |
| `codex/cleanup-small-tv-http-utf8` | `5520fbb7872642d6aca5d2a6b7bc6566baeadd79` |
| `codex/cyd-idf6-compat` | `9e320d7ef058de33926a99145fec78de386fb85f` |
| `codex/device-service-profiles` | `5e136b6eab95345fa6889463dc5b0e3125d792ef` |
| `codex/esp32c2-small-tv` | `320055a3c0cac0871929452b8be96518d7068a6e` |
| `codex/esp32c3-oled-audio` | `413834d79a1ac46570cdf4839f136e3b9a8e6ffd` |
| `codex/esp32c3-qio` | `b918b5889d5ed409bd59cbfa06e4b393d2e669fe` |
| `codex/fixed-work-clock` | `dcfa658f7fe0c20f8a11e3d9e1aa795968fa9ac0` |
| `codex/flash-write-audit` | `0860e568d4ccc3f74a0e4a0e46f25b1fb7a0939b` |
| `codex/hostfwd-backlog` | `c4d285f486bbd5d20797eaecd59e35d71d350e6c` |
| `codex/intro-audio-diagnosis` | `55850a4a3bd14246d5c46d0f88c8b59c9ad156df` |
| `codex/sdspi-latency` | `2aa423bde45ca8b593615c9a65212bb36ce1797c` |
| `codex/small-tv-ap-clients` | `21a8d6dd8ce9589e7ba46e3683d9774c4eb13d72` |
| `codex/small-tv-apsta` | `aab05d5de6fc9c6b0a784221d6629581a887679b` |
| `codex/small-tv-service-profile` | `1c7e4c0512c68efd6e6d11276bfe7a13c070b7bd` |
| `codex/small-tv-utf8-validation` | `5520fbb7872642d6aca5d2a6b7bc6566baeadd79` |
| `codex/small-tv-wifi-link` | `2a593f8d00c9be312ddc6e600dbb778f0e6459eb` |

## Known remote-only history

Origin task refs have local counterparts; the published SPI tip is an older
ancestor of the local diagnostic branch. There is no extra origin task change
requiring a separate merge in this known snapshot.

`upstream/fix/windows-dll-bundling` has three different commit IDs whose patches
are already equivalent in main. `upstream/test/github_ci` is also functionally
included: main's `4f4148e2f6` contains the checksum-path fix plus the tag-only
upload guard. The different patch ID does not establish missing functionality.

`upstream/esp-develop` has five genuinely new patches adding ESP32-C6 and shared
RISC-V PMA/WFI/IRQ changes (55 files, 3,302 additions). Treat that as a separate
C6 integration, especially alongside the C3 callback/ISA work; no local C6
qualification was found here. The old 9.2.0 branch has 88 equivalent patches
and one distinct S3-cache patch, `38dbc84a8476623b94b7b215d92ceb50777cd073`,
requiring its own S3 review rather than merging the old vendor branch wholesale.
`upstream/bugfix/ci_github` is a substantially divergent older history
(100 non-ancestor commits, 92 patch-unique), not a small current CI patch.
The other known upstream refs are already ancestors of main.

## Preserved workspace state

Main and ten other task worktrees were clean at the start of review. The C3 IRQ
worktree had an untracked `.build/` directory; it was left untouched. No paused
chat, test lane or physical device was resumed. These conclusions authorize
no merge themselves: the requested deliverable is this integration assessment.
