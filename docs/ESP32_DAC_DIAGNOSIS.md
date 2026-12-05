# ESP32 intro audio diagnosis, 2026-12-05

The missing PowerManga intro audio has multiple causes: the caller underfeeds
the DAC, and the emulator loses finite-chain audio and uses incompatible DMA
completion events. A separate incomplete peripheral reset explains the
timing-dependent DAC enable panic. These were isolated before changing QEMU.

Implementation commit: `a3c19129f79cdc5f83c41a1aa35c61515d651e35` on
`codex/intro-audio-diagnosis`. The executable and all verification inputs are
bound by the evidence below; no implementation merge is implied by this report.

## Launch and host settings

The frozen launch explicitly binds the ESP32 DAC to its audio backend, sets
both to 22,050 Hz, uses mono U8 output and nonzero model gain, and runs two CPUs
with single-thread TCG. Its Flash and SD drives use snapshots. It has no
`icount` option or audio-disable setting. The game requests intro music.

The caller observed inaudible DirectSound and SDL output with an unmuted,
full-volume QEMU session. Independent WAV controls bypass the Windows mixer
and reproduce the loss, so a speaker/mixer setting cannot explain that loss.
No system volume setting was changed. WAV verification establishes delivered
PCM, not physical speaker audibility.

All nine supplied frozen artifacts matched their manifest hashes and remained
unchanged. Their private locations, game images, ELF files and raw logs are
excluded from this report and its commits.

## Producer pacing

One 315-sample block lasts 14.2857 ms at 22,050 Hz. One block per callback with
a nominal 20 ms budget supplies at most 15,750 samples/s, or 71.43% of demand,
before additional SD/LCD work. In one frozen intro interval, 50 callbacks took
4.466 guest seconds: approximately 3,527 samples/s, or 16.0% of demand. This
normal-TCG guest observation is not physical CPU/SD performance.

The full frozen application advanced intro frames but captured only 8,411 WAV
frames (0.38145 s) over two 25-second host observation phases separated by a
normal reset. Driver-accepted sample counters do not establish delivery to
the backend. Caller pacing was corrected in a separate native-event firmware
build in the PowerManga project. Its reported full-application validation is
recorded below; the caller changes are not part of this QEMU implementation.

## Independent DMA and completion controls

`tools/test_esp32_i2s_dac.py` uses synthetic RAM descriptors and packed high-byte
U8 samples, dummy CPUs, exact virtual-clock steps and WAV output. It has no
firmware, SD, LCD, game assets or host speaker dependency. QMP closes each WAV
before its PCM is inspected.

| Control | Original runtime | Corrected runtime |
| --- | ---: | ---: |
| One finite 315-sample descriptor | 0 frames | 315 frames |
| Four finite 256-sample descriptors | 661 / 1,024 frames | 1,024 frames |
| Circular stream, one virtual second | 22,050 frames | 22,050 frames |
| TX/link stop then TX enable, no new DMA START | 630 frames in the drain-only candidate | 315 frames |

At NULL `next`, the old model immediately deactivated its software audio voice
while samples remained in its own FIFO. Retaining the voice only until that
FIFO emptied was also insufficient: a first candidate delivered only 220/315
frames because the host backend still had pending samples. The corrected
model keeps the voice active while TX remains enabled, allowing both queues
to drain; its empty callback is idle until new data or TX stop/reset.

The stock IDF 6.1.1 DAC driver recycles descriptors on DONE, not EOF. The final
model's interrupt contract is:

| Event | Condition |
| --- | --- |
| OUT_DONE, bit 11 | Every successfully consumed descriptor |
| OUT_EOF, bit 12 | Descriptor control bit 30 is set; update EOF descriptor address |
| OUT_TOTAL_EOF, bit 16 | Descriptor's next pointer is NULL |

The original model emitted EOF for every descriptor and never DONE. The
caller's legacy shim mapping DONE to EOF must be removed for the corrected
model. Unmarked stock DAC descriptors intentionally do not generate EOF.

The stock-driver fixture additionally exposed a stale START command: IDF's
read/modify/write STOP could restart the previous descriptor when TX was
re-enabled. A CPU-free no-new-START control reproduced a duplicate 315-sample
block. START/STOP now self-clear, STOP takes precedence over a simultaneous
START, and PARK reflects stopped DMA. The same unmodified IDF fixture then
delivered exactly 15,120 samples in order across three complete channel
create/enable/write/disable/delete cycles, with at most one U8 quantizer LSB
difference. The original installed binary times out in the same fixture.

## Reset and divide-by-zero

A normal full-application reset did not reproduce the panic in the observed
run. It is timing-dependent. QTest showed that full `system_reset` retained
I2S TX configuration, descriptor address and pending EOF. The SoC's explicit
peripheral-reset list omitted `i2s0`.

A controlled full-application experiment masked the emulated I2S interrupt,
allowed a real descriptor to complete, and then reset with its completion
pending. It reproduced IntegerDivideByZero twice. This was not a direct write
to a raw interrupt flag. The matching frozen ELF resolves PC `0x400e747b` to
IDF `dac_continuous.c:159`, the modulo by `used_desc_num`. At the reproduced
panic, `cur_index=0`, `used_desc_num=0`, and the driver FSM was WAIT. The stack
enters through `dac_priv_dma_enable` during `dac_continuous_enable`: the stale
completion reaches the callback before synchronous-mode bookkeeping exists.
The older supplied panic was not symbolized using the newer ELF.

Full peripheral reset now resets `i2s0`: FIFO and registers clear, OUT_LINK
parks, the timer is cancelled and the IRQ lowers. QTest verifies that enabling
native completion after reset produces no stale status and advancing the
clock cannot revive the previous DMA chain.

## Runtime provenance and SD settings

The caller's pinned SHA-256 is
`f6a5f29315d1bea5c99b74890a99c86c70886fdc0d50f24f62c24cdda43abc35`,
also recorded in this repository's historical validation. The installed and
base-build SHA-256 is
`2d9df6b4d9b9717da0ecfb416bcff2d5ec0ac61692083df336f0f15a8dd21ecd`,
with installed source marker `53814f1ebc2f8084736034aedd23ac6b16f8f6c1`.
Both reproduce the relevant DMA, event and reset defects. Identical controls
and version strings are not a claim of complete binary/source identity.

The isolated final executable is `.build/native/qemu-system-xtensa-audio.exe`
in this task worktree. SHA-256:
`18ca21a449509ea9254739ec0260a88d845a9f17b2e7dd10dd82b9c10c09f19e`.
It compiles only the two changed model files and relinks the existing native
base objects into a separate output. Local `build-provenance.json` inventories
the compiler/link inputs and source digests. This is an isolated incremental
build, not a clean rebuild of every QEMU object. The shared installed and base
build binaries were not replaced.

`sdspi-timing` remains **off by default**. All `ssi-sd` read access,
sequential-access, jitter and tail properties remain zero by default. The
caller's launch enables SD attachment but none of those timing properties,
so it retains synchronous legacy SD behavior. No SPI/SD timing source changes
are included. These tests do not establish physical FPS or a movie speedup.

## Reproduction and checks

Build the native model from this branch using the established MSYS2 build
configuration, keeping its output separate from the installed executable.
For the already built isolated executable, from this task worktree:

```powershell
python tools/test_esp32_i2s_dac.py `
  --qemu .build/native/qemu-system-xtensa-audio.exe `
  --rom-dir ../../pc-bios --out .build/dac-qtest-new
./tools/build_dac_fixture.ps1 -IdfPath <ESP-IDF-6.1.1> `
  -IdfToolsPath <installed-idf-tools> -Output .build/dac-guest-new
python tools/run_dac_fixture.py `
  --qemu .build/native/qemu-system-xtensa-audio.exe `
  --rom-dir ../../pc-bios --guest-build .build/dac-guest-new `
  --out .build/dac-native-new
python tools/test_esp32_sdspi_latency.py `
  --qemu .build/native/qemu-system-xtensa-audio.exe `
  --rom-dir ../../pc-bios --out .build/sdspi-new
```

Use fresh output directories and a Python environment with the existing test
dependencies. QMP uses localhost only. The native fixture has no legacy
interrupt shim and uses no board, network, SD card or game resources.

The final synthetic suite passes 71 checks, the stock-driver fixture passes
all five delivery/lifecycle checks, and the unchanged SD timing test passes
1,845 transfers. See [the compact evidence](validation/esp32-dac-20261205.json).
Raw traces and executable artifacts stay in ignored local build directories.

A separate link-before-TX control also found that starting the DMA link more
than one virtual nanosecond before TX can drop that start. The caller uses
TX-before-link order. That unrelated ordering limitation is recorded, not
changed by this fix. Full migration, physical hardware, full-game timing and
host speaker audibility are outside these synthetic controls.

## Consumer application validation

On 2026-12-05 the PowerManga chat reported the following results against the
final `18ca21a449509ea9254739ec0260a88d845a9f17b2e7dd10dd82b9c10c09f19e`
executable, using the native-event firmware and corrected producer. These are
consumer-side results reported by the owning chat, distinct from the model
controls executed in this repository. Detailed application input hashes and
artifacts remain with that project's sanitized evidence.

| Application suite | Passed checks |
| --- | ---: |
| Shared core | 21 |
| Full PowerManga -> B -> PowerManga phases, guardians, ending and heap cleanup | 32 |
| Complete intro and audio | 31 |
| Full-system reset during active intro playback | 12 |

### Complete intro audio

Host WAV captured 2,663,647 frames against 2,585,836 driver-written PCM samples;
the capture includes additional silence. Intro-specific PCM was nonsilent,
and the producer supplied more than one 315-sample block per game callback.
This establishes substantial delivered intro audio, not merely successful
driver submissions. Frame counts including silence do not prove uninterrupted
playback or exact application PCM identity.

### Full-system reset during playback

After reset, the complete intro/game session finished with fresh state/RNG,
exact heap restoration, zero forced game-resource cleanup and an erased code
arena, without a panic. These checks establish the reported QEMU application
scenario; they do not establish physical timing or continuous-audio guarantees.

## Integration journal

2026-12-05: After diagnosis, the user explicitly authorized merging and pushing
the QEMU changes. Merge `ab6c81f4144eb6e0cafa385a77e8a94376f8600f` integrates
implementation `a3c19129f79cdc5f83c41a1aa35c61515d651e35` and report
`55850a4a3b` into main. The catalog records the retained task branch separately.
The merged model/test sources match the verified task branch, and all 71 DAC
controls also pass from the main worktree with the same isolated executable.
The final native IDF and SD timing results above use that exact executable.
Installed/base binaries and the frozen application inputs remain unchanged.
Full-intro caller-pacing and live-output acceptance are coordinated separately
in the PowerManga chat; no physical performance result is inferred here.
The non-force source-only push through `2bae60896fd36f05df5b6bde276fb967626b1bd9`
was verified on `origin/main` after inspecting every newly exposed commit and
file version. Generated executables, private application inputs and raw logs
remain local and are not part of the publication.
