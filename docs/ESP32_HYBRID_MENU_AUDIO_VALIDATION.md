# Hybrid menu audio fixes and qualification, 2026-12-06

Historical endpoint/reset qualification. The later
[bounded-FIFO and held-output qualification](ESP32_DAC_FIFO_TIMING.md) records
the new candidate and its exact no-icount fresh-data pass; this report's older
executable and failed host-paced result remain unchanged evidence.

The isolated PCM endpoint and I2S0 peripheral-reset fixes are complete and
qualified for **deterministic virtual-clock validation**. Host-paced playback
is not qualified. The original GUI interrupt-WDT and reported rasping remain
open. The [sanitized receipt](validation/hybrid-menu-audio-20261206.json)
binds the source, executable, controls and remaining limits.

## Source and executable

Branch: `codex/hybrid-menu-audio`, based on main `e0f979639a`.

| Commit | Completed change |
| --- | --- |
| `f2f77a384c4360ce4dcf6be1eff03eb9c66bafcf` | Correct integer unsigned PCM midpoint and add full-byte-range regression. |
| `b39c822c54a3552772223e19cf616cdf9d5db042` | Wire the DPORT I2S0 reset latch and add CPU/peripheral reset isolation checks. |
| `04678965a36e5ef924f8c487d40d8b73aebcc37c` | Make the stock-driver test clock explicit and check the complete synthetic Flash image. |

These are local commits; inspect with `git show <full-sha>`. No implementation
merge or push is implied.

Executable in the task worktree:
`.build/native/qemu-system-xtensa-hybrid-audio.exe`.
SHA-256:
`ea85cbf575493eebd0dba25677c3b4ef540b92e2112947c2a8ef00d5e1b005c7`.

This is an isolated incremental build, not a full clean rebuild. Eight objects
were recompiled: mixer, I2S DAC, DPORT, SoC, interrupt matrix, cross-core
interrupts, RTC control and timer/watchdog. The source include closure has
three device-layout consumers (I2S, DPORT and SoC), all rebuilt against the task
headers; the IRQ/timer objects were also rebuilt as a consistency control.
All 693 recorded link-input hashes and all compiled source bytes were checked
again. Full local compiler commands, source hashes and retained-object hashes
are in `.build/native/provenance.json`, SHA-256
`715da6010a2092c2ad614693a82d71127070058751128d502957a62832684bdd`.
The root Ninja dependency database was unreadable and was not used to certify
the include closure. Rebuilding the extra IRQ/timer objects did not remove the
host-paced sample replay below.

The installed and base executables retain SHA-256
`2d9df6b4d9b9717da0ecfb416bcff2d5ec0ac61692083df336f0f15a8dd21ecd`.
All private firmware/media, native PCM, raw logs and generated binaries remain
local and excluded from these commits. Other paused chats/worktrees, physical
devices and installed executables were not changed.

## PCM endpoint checks

The integer unsigned converter used midpoint 127 for U8. At full gain, byte 255
became +2^31 internally and overflowed the signed 64-bit nominal-volume product.
At the negative clipping boundary, adding 127 could produce -1 and wrap to 255.
The integer midpoint is now 128; the floating-point path is unchanged.

`tools/test_esp32_dac_pcm.py` sends all 256 byte values through synthetic RAM
descriptors, with volume 50/100, mono/stereo and U8/S16 output at 22,050 Hz,
plus 44,100-Hz stereo S16. All nine cases / **54 checks** pass: every expected
frame arrives, the sweep is monotonic, stereo channels agree, and the scalar
centered-PCM reference differs by at most one output quantizer unit.
The unchanged baseline fails the same conversion oracle. Mono output retains
the existing sum of identical L/R channels; volume 100 can therefore clip.
This change does not normalize that mono gain.

The stationary menu's full-gain source spans 17..239, so the generic byte-255
fault does not establish the cause of its reported noise. The earlier baseline
stereo-S16 capture's final eight seconds matched native menu interpolation
within one S16 unit, with no skipped samples or rail hits. The separate mono-U8
capture's nine spikes were conversion artifacts and used different settings.

## DPORT and actual firmware warm restart

Stock IDF 6.1.1 explicitly pulses `DPORT_PERIP_RST_EN.I2S0_RST` before its
CPU software restart and when acquiring I2S. QEMU previously ignored the latch.
CPU-only reset correctly preserved peripherals, including pending DONE; the
subsequent driver enable could invoke the completion callback with zero used
descriptors and divide by zero.

The latch now retains readback and drives I2S0's reset input. Assertion clears
FIFO/registers/IRQ, cancels DMA and blocks writes while held. Release permits
a fresh start. CPU-only reset continues to preserve peripheral state. Other
reset bits retain readback without gaining unrelated device behavior.

`tools/test_esp32_i2s_reset.py` passes **19 checks**, covering real masked DONE,
CPU reset/cause, unrelated-bit isolation, held reset across CPU reset, clean
reenable, cancelled old DMA, fresh DMA, repeated reset and full-system reset.
The baseline fails the reset oracle. The existing **71 DAC checks** also pass.

The frozen application source is `146b23b568d15f3b752305e8d2067f440c25f4c0`.
The paired headless control uses its unchanged ELF/Flash/SD and fixed icount
shift 3. Physical-MMIO debugger access masks I2S completion, then verifies real
DONE/TEOF (`RAW=0x10800`, `ENA=0`). The debugger creates the existing routine's
80-byte stack frame and transfers to `esp_restart_noos` just after its entry
instruction. There are no dummy-call return breakpoints and no firmware edits.
This is a deliberate API-path control, not a spontaneous GUI-panic reproduction.

| Same restart intervention | Pinned baseline | Qualified candidate |
| --- | --- | --- |
| CPU software reset | Observed | Observed |
| Driver startup after reset | `IntegerDivideByZero` | DAC starts normally |
| Post-reset menu | Not reached before panic | Reached; no panic |
| Input hashes | Unchanged | Unchanged |
| Host observation | 29.688 s | 50.172 s |

An initial harness used a debugger dummy call and did not establish the pending
precondition; another stopped immediately on the expected detach. Neither is
counted as validation. Physical-MMIO access and explicit detach corrected the
control without changing reset semantics.

## Stock IDF and shared-device regressions

The unchanged stock-IDF fixture completes three create/enable/write/disable/
delete lifecycles. With `--icount-shift 3`, all **five checks** pass and exactly
**15,120 ordered samples** reach WAV, within one U8 quantizer unit. All input
hashes remain exact. The runner records its selected clock and preserves the
previous host-paced default when the option is omitted.

The final executable also passes **274 IDF6 MMIO checks**, **1,845 synthetic
SDSPI transfers**, multi-block/stop behavior and all five invalid-latency-property
rejections. The first extra MMIO invocation omitted required hash/source
arguments and never ran; the corrected invocation completed all 274 checks.
An early reset test assumed an unmapped DPORT address alias; that invalid test
was corrected to exercise the documented latch address.

## Host-paced timing, GUI WDT and rasping

The current candidate's host-paced stock-IDF test **fails**: 16,222 waveform
samples arrive where the oracle requires 15,120. Earlier isolated variants
produced 16,065..16,223. These are repeated waveform samples, not inserted
silence. The baseline's corresponding run produced exactly 15,120. Mixer-only
passes, while reset-only exposes the timing issue. Local instrumentation shows
initial DONE coalescing before the guest services its first completion IRQ;
adding observation can change the outcome. Fixed-icount passes do not waive
this failure. No acknowledgement, descriptor or PCM oracle was weakened to
force a pass, and no host-throughput calibration is claimed.

The GUI-WDT's CPU0 stack is at interrupt-mask restoration in
`xTaskGetSchedulerState`, before the semaphore blocking path; that function
does not take the kernel lock. CPU1 is in its normal idle interrupt wait. These
stacks do not establish a missing LCD completion or guest lock deadlock. Device
watchdogs use virtual-clock deadlines, which follow host elapsed time in the
no-icount launch. The original GUI host stall/scheduling cause remains open.

DirectSound defaults to stereo S16 at 44,100 Hz, with a requested 92,880-us
secondary buffer and 10,000-us startup latency. Its buffer plays in a loop;
the common audio loop does not write when no mixed frames are live. The HMP
capture tap records newly mixed batches and can omit old ring-buffer audio
replayed by the host device during an underrun. A clean tap therefore cannot
by itself establish clean audible output. This is a source-supported hypothesis
for the caller's separate SDL/DirectSound comparison, not an acoustic diagnosis.

## Reproduction scope

Use the task executable and fresh output directories with the existing ROMs:

```powershell
python tools/test_esp32_dac_pcm.py --qemu <candidate> --rom-dir <roms> --out <fresh>
python tools/test_esp32_i2s_reset.py --qemu <candidate> --rom-dir <roms> --out <fresh>
python tools/test_esp32_i2s_dac.py --qemu <candidate> --rom-dir <roms> --out <fresh>
python tools/run_dac_fixture.py --qemu <candidate> --rom-dir <roms> --guest-build <stock-idf-fixture> --out <fresh> --icount-shift 3
python tools/test_esp32_sdspi_latency.py --qemu <candidate> --rom-dir <roms> --out <fresh>
python tools/test_esp32_idf6_compat.py --qemu <candidate> --qemu-sha256 ea85cbf575493eebd0dba25677c3b4ef540b92e2112947c2a8ef00d5e1b005c7 --source-root . --rom-dir <roms> --out <fresh>
```

Frozen-application controls and raw evidence remain under the task's ignored
`.build` and main's `.tmp/hybrid-audio-20261205`. The final synthetic suite is
`qualification-1796555552787058100`; the corrected MMIO run is
`idf6-final-20261206`. Firmware launch must retain snapshots and use
`-accel tcg,thread=single -icount shift=3,align=off,sleep=off` for this qualified
scope. No real-time continuity, acoustic, physical CPU/RAM/latency or board
acceptance is implied.
