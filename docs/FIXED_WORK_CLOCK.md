# Fixed work versus game time, 2026-12-05

The separate compute fixture confirms that the virtual clock is not globally
slowed by the game's roughly twofold deadline miss. The measured game spends
most of its callback time in the engine/resource path, then LCD output. A
repeat of the identical compute workload also detects substantial unrelated
host contention while guest timer time continues to track host elapsed time.

Implementation: `5f6b458d07d33c77ee0d4edd7e6550d47cd7900b`.
The [numeric evidence](validation/fixed-work-clock-20261205.json) binds the
guest ELF, actual loop bytes, source files and unchanged QEMU executable.

## Fixed-work control

The new ESP-IDF 6.1.1 firmware has no SD/FatFS, LCD or DAC driver. It executes
a register-only kernel in `.iram0.text`, without file access, frame drawing,
audio output, timer reads or logging inside the loop. The loop executes three
32-bit LCG updates, a decrement and a conditional branch: **eight guest
instructions per iteration**, verified from the final ELF machine code.
Both the guest and an independent host jump-ahead oracle verify the result.
Three numeric tests also check the oracle against naive updates and validate
clock-fit units/offsets.

The test completes a fixed number of iterations; it does not stop when a timer
expires. Counts below are **iterations**, not instructions. Each positive
count is repeated three times per run. Six no-work handshakes bound observer
overhead. An initial alignment-padding mistake was caught before measurement;
that invalid guest run is excluded. A valid shorter pilot selected durations
large enough to reduce handshake overhead; it is not part of this comparison.

| Iterations per sample | Logical loop instructions | Median host seconds before game | Median host seconds after game |
| ---: | ---: | ---: | ---: |
| 128,000,000 | 1,024,000,000 | 0.347507 | 0.360910 |
| 512,000,000 | 4,096,000,000 | 1.376897 | 1.577099 |
| 1,024,000,000 | 8,192,000,000 | 2.792755 | 4.491059 |

The serial sequence was compute -> unchanged headless game -> identical
compute. There were no concurrent benchmarks or builds from the coordinating
chats. Other host tasks were preserved. During the after-control, whole-host
load rose to approximately 81-86%, compared with 16-20% during the first
control. The shared vCPU thread received approximately 75% of a host core in
the longest after-control, versus 99% before. Its observed wall-time increase
is retained, not discarded or attributed to running the game. This is not a
controlled causal test of a particular competing host process.

The first longest group ranges from 2.754 to 2.820 s; the second ranges from
2.953 to 4.497 s. Windows CPU-accounting quantization affects short samples,
so their reported CPU/wall ratios can slightly exceed one. Whole-host busy
fractions cover all 12 logical CPUs, while vCPU utilization is relative to
one host core; those denominators are different.

## Clock passage versus completed instructions

Actual guest calls to `esp_timer_get_time` and `RSR.CCOUNT` bracket each loop.
Host `perf_counter_ns` brackets a UART GO request and the completed result.
Host intervals include UART/observer latency; no-work median round trips are
1.602 ms before and 3.484 ms after. That overhead is reported, not silently
subtracted. UART uses TCP no-delay and 1 ms observer polling. The observer
connects while QEMU is initially paused, then uses no pauses/resets during
measurement. Printing and task yielding occur outside the guest-timed loop.

The fit across all result timestamps is 1.000017 guest seconds per host second
before the game and 0.999934 after, with maximum fit residuals of 0.292 and
1.399 ms. These are observations for these sessions, not an accuracy guarantee.
CCOUNT deltas divided by fresh guest elapsed time are approximately 239.986-
239.999 million ticks/s, consistent with the configured 240 MHz time base.
They are not executed-instruction counts or physical CPU-cycle measurements.

For example, 1.024 billion **iterations** mean 8.192 billion logical kernel
instructions; the first 2.793-second median implies about 2.93 billion such
instructions per host second for this unusually favorable loop. This number
is not general game MIPS, a physical MHz value, an IPC measurement or a speed
factor for a real ESP32. The fixture deliberately avoids the memory access,
branch diversity, device callbacks and synchronization of the game.

## Matched frozen-game repeat

The new repeat uses the same reviewed game Flash, game card, native-event
runtime and collector as the owning PowerManga project's previous measurement.
Their exact hashes were checked locally before launch and remained unchanged.
Private application input paths, media, ELF/debug data and raw receipts are
excluded from this publication. The reviewed historical report's digest is
recorded in the numeric evidence; its detailed inputs remain with that project.

Both workloads use the same unchanged QEMU SHA-256
`18ca21a449509ea9254739ec0260a88d845a9f17b2e7dd10dd82b9c10c09f19e`,
single-thread TCG, two virtual CPUs and **no `-icount`**. ROM files in the two
existing ROM directories are byte-identical. The compute machine omits SD and
display attachments. The game deliberately retains emulated SD, LCD and DAC
work, with no visible window and a WAV backend. Its default SD timing remains
synchronous; no artificial wire/access latency properties are enabled.

The new game repeat completes intro frames 50 through 650 (600 intervals) in
42.251 s, or **14.20 frames/host second**. The configured 35,000 us/frame
schedule calls for 21.000 s, or 28.57 FPS: the measured window takes **2.012x**
its scheduled time. The fresh guest intro-duration event is 46.257 s for the
complete 658-frame intro, versus its nominal 23.030 s. Those two windows have
different boundaries.

| Mean elapsed work per callback | Intro: 659 callbacks | Menu: 245 callbacks | Brief play: 14 callbacks |
| --- | ---: | ---: | ---: |
| Engine, including resources | 57.996 ms | 92.646 ms | 67.974 ms |
| Audio production | 1.510 ms | 1.637 ms | 1.616 ms |
| Video output | 12.168 ms | 12.812 ms | 11.111 ms |
| Sum of measured categories | 71.674 ms | 107.095 ms | 80.701 ms |

For intro callbacks, these measured categories divide approximately into
80.92% engine/resources, 16.98% video and 2.11% audio. The engine category
includes SD resource reads, decoding, game logic, waits and host scheduling;
**the control does not separately attribute SD versus decoding inside it**.
Video work includes the guest LCD/SPI path even with the host window hidden.
The averages include phase boundaries and omit some common-core/observer work;
they are not an exact accounting of the middle 600-frame window.

The whole game session uses 0.940 of one host core for the shared vCPU thread
and 1.012 for the whole QEMU process, with 23.0% whole-host load. The new repeat
is somewhat faster than the historical headless 13.72 FPS and visible 12.99
FPS runs, under different host load. All use the same game/runtime inputs.
This variation is not claimed as a code or isolated display-backend speedup.
Average driver PCM supply is 71.6% of session wall demand; it is not an exact
audio-underrun count or proof of uninterrupted playback.

The measured engine/resource path alone already exceeds the 35 ms movie
schedule and the common core's nominal 20 ms callback budget. Removing the
host window does not remove that work. A near-1 timer/wall ratio therefore
coexists with missed frame/audio deadlines; it cannot validate execution speed.
No physical-board speed or real-device deadline conclusion follows.

## Reproduction and preservation

From this task worktree, using the installed IDF Python/toolchain and fresh
ignored output directories:

```powershell
./tools/build_fixed_work_fixture.ps1 -IdfPath <ESP-IDF-6.1.1> `
  -IdfToolsPath <installed-idf-tools> -Output .build/guest-new
python tools/verify_fixed_work_fixture.py --guest-build .build/guest-new `
  --out .build/kernel-proof-new.json
python -m unittest discover -s tools -p test_fixed_work_measurement.py -v
python tools/run_fixed_work_fixture.py --qemu <existing-QEMU-executable> `
  --rom-dir <existing-ROM-directory> --dll-dir <existing-runtime-DLL-directory> `
  --guest-build .build/guest-new --out .build/compute-new `
  --protect-binary <installed-QEMU-executable>
```

Host CPU accounting in this collector requires Windows. The kernel verifier
is intentionally tied to the reviewed IDF/toolchain encoding: a different
encoding must be disassembled and reviewed before reporting eight instructions
per iteration. Raw timing reports contain local commands and receipts and stay
under ignored `.build/`; only numeric sanitized evidence is committed.

The installed/base executable SHA-256 remains
`2d9df6b4d9b9717da0ecfb416bcff2d5ec0ac61692083df336f0f15a8dd21ecd`.
The measured isolated executable also retains its original hash. No QEMU
model file or timing option was changed, no QEMU executable was rebuilt or
replaced, no physical device was accessed, and source game media used snapshots.
Only the separate synthetic guest firmware was built.

## Integration journal

2026-12-05: The user authorized merging and pushing the completed test and
report. Merge `5423b2e7438b490d10253cdb7a2079985d6a3f0e` integrates fixture
`5f6b458d07d33c77ee0d4edd7e6550d47cd7900b` and evidence `dcfa658f7f`.
All three numeric controls and the final ELF machine-code/component checks
also pass from the main worktree. Both 15-sample compute controls and the
frozen-game repeat completed with unchanged inputs. The catalog records the
retained task worktree. Only source and sanitized numeric evidence are intended
for the authorized push; generated firmware, private game inputs and raw
receipts remain local. Existing unrelated main commits/worktrees are preserved.
