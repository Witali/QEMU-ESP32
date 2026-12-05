# PowerManga GPL menu diagnosis, 2026-12-05

The frozen failure is a guest allocation failure, followed by unchecked menu
transition handling. It is not evidence of a QEMU arrow-delivery defect.
Down selects `MENU_ORDER_ITEM` correctly. The eleventh GPL text row cannot
allocate its 1,472-byte character array; `menu_section_set(SECTION_ORDER)`
returns false, but `menu_item_selected` still starts closing the menu.
The resulting `menu=0, section=0, level=-1` therefore resembles a lost key.

No emulator implementation or installed executable was changed. No firmware,
game worktree, physical device, serial port or remote publication was modified.

## Frozen inputs and provenance

- Guest source: `1cdd93015368a8a8ed017b04bfd9d4220196c667`, ESP-IDF 6.1.1,
  classic ESP32, 4 MiB Flash, no PSRAM, original engine, native FAT16/SDSPI,
  GPIO26 QOA DAC, 70 Hz logic and 35 Hz presenter. No BPF1 decoder is involved.
- Installed QEMU SHA-256:
  `2d9df6b4d9b9717da0ecfb416bcff2d5ec0ac61692083df336f0f15a8dd21ecd`.
  The installed source marker is
  `53814f1ebc2f8084736034aedd23ac6b16f8f6c1`. Current main is different;
  this report tests the actual installed binary, not an assumed source build.
- Flash SHA-256:
  `f1b975391f00338567ca09606e502b9b9255cd90b7dbd910fec28c5aa9a91892`.
- ELF SHA-256:
  `0248d940c74e158a6ac92f01e4c15b11242f1d9b77820bce0d7df35125f2a01a`.
  This matches the application ELF hash embedded in the frozen flash image.
- SD image SHA-256:
  `424bfe5ae8c5dc2f1d0531d406f81ed6bd3f29d255c4cbee1d38fd88925a5c1e`.
  Its public asset pack is 8,104,900 bytes, SHA-256
  `436a722be6f8de0418fdbd8c0a03414cce03776d2cae50be8fc8ef06e2baa6c5`.

The reproduction retains the supplied two-CPU realtime launch, synthetic SD
timing, WAV output, display-none and QMP keyboard injection. Both drives use
snapshot mode. The settings sequence is unchanged: difficulty 3/2, volume
minus/equal, music off/on, then Down, 150 ms host delay and Enter. The independent
ASCII control substitutes only `s` for Down. Both fail with the same three
allocation errors, also present in the original supplied UART log.

## Independent keyboard control

Test commit: `d575da59e6b714a3e50b90d7009317a82cc150d2` on
`codex/input-diagnosis`. The CPU-free test has synthetic erased flash, no guest
firmware, no SD image and no speaker dependency. It sends QMP `send-key`, waits
for actual UART0 FIFO occupancy, reads every byte through MMIO, then advances
virtual time through key release.

| Key | UART0 bytes (hex) |
| --- | --- |
| Down / Up / Right / Left | `1b5b42` / `1b5b41` / `1b5b43` / `1b5b44` |
| S / W / D / A | `73` / `77` / `64` / `61` |
| Enter / Escape | `0d` / `1b1b` |

All ten cases pass on the exact installed binary, with zero release bytes.
An initial probe sampled before QEMU's queued input dispatch and was corrected
to wait for FIFO occupancy; that probe is not evidence of byte loss.

From this task worktree, using the existing Python environment:

```powershell
python tools/test_esp32_keyboard_uart.py `
  --qemu ../../bin/qemu-system-xtensa.exe `
  --rom-dir ../../share/qemu --out .build/keyboard-uart-fresh
```

## Guest trace and allocation size

A late-attached GDB control installs breakpoints only after the complete intro
and settings sequence. With the original 150 ms key gap it records:

1. The `SECTION_ORDER` branch is reached with selected item 1, menu 1 and
   previous section 0.
2. `memory_allocation(1472)` returns NULL. The post-entry stack passes through
   `sprites_string_create(size=16, coordy=295)`, `order_initialize`,
   `menu_section_set`, and `menu_item_selected(item_num=MENU_ORDER_ITEM)`.
3. GPL row pointers 0 through 9 are allocated; row 10 is NULL. The section
   remains 0 when initialization fails.

The actual target ELF gives `sizeof(sprite_char_struct)=92` and
`sizeof(sprite_string_struct)=96`. The 11 by 16 GPL character grid needs these
raw allocations, before allocator overhead and alignment:

| Allocation | Bytes |
| --- | ---: |
| Eleven 16-character arrays | 16,192 |
| Eleven string objects | 1,056 |
| Eleven target pointers | 44 |
| Text character buffer | 176 |
| Total in 24 allocations | 17,468 |

The supplied preselection state reports 17,532 free internal byte-capable heap
bytes and a 16,384-byte largest block. The raw grid total leaves only 64 bytes
for overhead; it is not a valid memory admission budget. The failed final-row
allocation is observed directly, rather than inferred solely from this sum.
This diagnosis does not quantify every heap's fragmentation or a safe margin.
The keystroke command table already uses mapped Flash in this frozen source;
allocating another 20 KiB command buffer is not the observed failure.

The normal, uninstrumented UART contains `malloc() return NULL; size request
1472 bytes`, followed by the character-array and `order_initialize` failures.
The existing harness's `alive()` check does not recognize these errors, so it
waits until its section assertion times out.

## Firmware and harness proposals for the owning project

These are proposals, not implemented or integrated fixes:

- In the generated `menu.c` adaptation, check
  `menu_section_set(SECTION_ORDER)` before changing `menu_status` or disabling
  scroll text. A failed section creation must leave a usable menu and report
  the error. The existing `pm_engine_menu_cache_release` cleans partial GPL
  rows whenever the section remains 0; retain and test that cleanup.
- Admit the complete GPL allocation with allocator overhead and a measured
  margin, or reduce/release suitable guest memory while preserving the original
  11 by 16 text grid, fonts and behavior. Error handling alone does not make
  GPL available. Increasing guest RAM or omitting the section is not acceptance.
- Make the functional harness fail immediately on these guest allocation
  diagnostics, while retaining the requirement `section=4, menu=0`. Keep both
  arrow and ASCII controls. Do not replace this with a longer sleep or a weaker
  section assertion.
- Verify repeated GPL/about/menu entry and exit, allocation-failure recovery,
  heap restoration, original game startup and the existing full functional
  suite on the corrected guest. The owning chat must integrate source changes.

## Scope, rejected hypotheses and retained evidence

The raw keyboard bytes and correct `MENU_ORDER_ITEM` selection rule out lost
CSI bytes, a missing Down pulse, and bounded-batch pulse consumption as the
cause of this observed timeout. ASCII S reproduces the same allocation failure.
A separate 2-second gap still reaches the same failure. Host scheduling and
GDB change elapsed timing but cannot account for the uninstrumented allocator
diagnostics. No conclusion about physical FPS, audio continuity or host speaker
audibility follows from these checks.

Early GDB controls with optimized locals, unsupported Python scripting,
incomplete attach setup or frequent per-frame stops are excluded from the
causal trace. Their apparent missing input is observer-dependent. Pre-ENTRY
register arguments are not used as evidence. Software line breakpoints in an
optimized CSI loop also do not necessarily fire once for every byte.

Compact sanitized evidence is in
[the validation record](validation/esp32-menu-input-20261205.json). Private
raw UART/GDB traces, screenshots, WAV files, per-run commands and the local
reproducer remain under this task worktree's ignored `.build/` directory:
`arrow-baseline2`, `ascii-baseline`, `arrow-probe-late`, `allocation-arrow2`,
and `keyboard-uart-installed3`. `diagnose_game_input.py` and the final
`allocation-probe.gdb` remain there as well. No raw application artifact is
included in a commit. The installed executable, Flash and SD hashes were
checked before and after the completed runs.

## Coordination checkpoint before pause, 2026-12-05

The human requested saving, committing and pushing current progress, then
pausing this QEMU coordination chat. Diagnosis and the ten keyboard controls
are complete. The independently owned PowerManga correction and full-suite
qualification remain separate from this QEMU source checkpoint.

PowerManga implementation `dd51b6aca528ee075274d4136e27c8abec7d5ae2`
places integer-only character animation state in word-addressable IRAM,
retaining the target's 92-byte character layout and original offsets. Strings,
floats and pixels remain in byte-addressable memory. GPL/about initialization
failures retain a usable menu and immediately release partial allocations.
The owner reports 27 allocation-failure/re-entry controls with exact heap
restoration, 171 complete host tests, and a successful physical-target build
of 2,031,120 bytes with 496 bytes of application-partition headroom. This is
build evidence, not a new physical-device test.

The first complete native-SDSPI/WAV attempt passed all 42 phase controls,
14 guardians and the 140-frame resident ending, but failed the cumulative
600-second host guard during the following silent progression chain. It is
retained as a failed run, not a full functional pass.

PowerManga follow-up `501c3b4de9767da05f2a677f4851cbe7ee852dc2`
adds QEMU-only telemetry every 1,024 progression updates. It retains the
original 70,000-update bound and every functional predicate, including the
150 ms key gap and GPL `section=4, menu=0`. The harness keeps 600 seconds for
phase/boss/movie checks, then requires progression advancement within 90
seconds and a separate hard 1,200-second chain limit. Both diagnostic-guard
tests pass. The repeat reached the ending at guest time 584.682 s, started
progression at 584.683 s, and recorded:

| Updates | Guest time (s) | Level |
| --- | ---: | ---: |
| 1,024 | 607.100 | 1 |
| 2,048 | 628.615 | 4 |
| 3,072 | 648.798 | 6 |

These observations establish actual advancement in the repeat. They do not
retroactively turn the first timeout into a pass. At this reviewed checkpoint
the repeat has no final report or clean-quit result, and no GPL main merge or
publication is claimed. The owning PowerManga chat retains the human's request
to finish validation and then merge/push. It was also asked to publish its
current task checkpoint with the incomplete status explicit. Only this QEMU
coordination chat is paused; COM8 remains with the board owner.

On resume, inspect the owning project's journal, `main`, remote tip and
existing test report/process before starting another run or merge. The repeat
is recorded under that project's `build/gpl-native-qemu/run-progress-functional`;
the original failed attempt is `run-functional`. Its installed emulator remains
the exact binary identified above. No emulator implementation fix is pending
in this branch. Do not infer completed validation or a successful push from a
saved local commit alone.
