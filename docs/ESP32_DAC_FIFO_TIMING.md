# Bounded DAC FIFO, EOF phases and held output, 2026-12-06

The isolated model correction is implemented and qualified for the configured
classic ESP32 DAC path. The stock IDF 6.1.1 guest now preserves exactly 15,120
fresh conversions in fixed-clock, paced-icount and no-icount controls. New
conversions and constant held output have independent oracles. Game menu PCM,
actual Windows render and the original GUI interrupt-WDT remain consumer gates.

Source: local commit `204c719d65cdc8892dcbd2143a9d217d89a6c104` on
`codex/hybrid-menu-audio`, following the frozen pre-change phase evidence at
`970d9997e22b7a292f5e7629de000069887ad68b`. Inspect with `git show <full-sha>`.
No implementation merge, push, installed replacement or physical-board action
is implied. The [sanitized receipt](validation/dac-fifo-timing-20261206.json)
binds the source, executable, build manifest, controls and limits.

## Executable and provenance

Task-local executable: `.build/fifo-timing/qemu-system-xtensa-fifo-timing.exe`.

SHA-256:
`b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf`.

This is an isolated incremental build. All eight objects were compiled anew:
mixer, I2S DAC, DPORT, SoC, interrupt matrix, cross-core interrupts, RTC control
and timer/watchdog. The enlarged I2S state is therefore also compiled into the
SoC/layout consumers. All 693 recorded link inputs and compiled source hashes
were verified again. Full commands and input hashes remain in the local
`.build/fifo-timing/provenance.json`, SHA-256
`0eb2c8f2f41b4d8cd4cef1339644654087385d41cc0f4ff5c35dee55cf6bb4c5`.
Compiled source bytes are retained in that directory's `source-snapshot`.
The unreadable root Ninja dependency database was not used as evidence.

Preserved executables, old objects and old source snapshot were rechecked:

| Preserved input | SHA-256 |
| --- | --- |
| Original baseline | `18ca21a449509ea9254739ec0260a88d845a9f17b2e7dd10dd82b9c10c09f19e` |
| Earlier fixed-clock candidate | `ea85cbf575493eebd0dba25677c3b4ef540b92e2112947c2a8ef00d5e1b005c7` |
| Installed and root base executables | `2d9df6b4d9b9717da0ecfb416bcff2d5ec0ac61692083df336f0f15a8dd21ecd` |

## Hardware-backed behavior and its limits

The [contract and source anchors](ESP32_DAC_UNDERRUN_CONTRACT.md) separate
descriptor fetch, FIFO drain, DAC conversion, driver bookkeeping and host
rendering. The configured stock synchronous API converts supplied data once
and holds the final DAC voltage. Explicit cyclic mode remains cyclic. This
does not select a guessed startup/reset voltage or automatic midpoint silence.

The old model completed a 2,046-sample descriptor at virtual 1 ns, including
FIFO-pop EOF, independent of the EOF-mode bit. The documented FIFO is 64
32-bit words; TX FIFO mode 1 expands each configured 16-bit mono input to a
word. Mode 0 packs two 16-bit samples per word. The correction uses those
64/128-sample bounds instead of treating the 65,536-byte host queue as a FIFO.

The model now:

- Fetches only into available FIFO space and writes descriptor ownership back
  after that buffer has passed through the bounded fetch stage. DONE and link
  exhaustion remain separate from the last sample's physical-output phase.
- Raises marked EOF at the selected FIFO-push or FIFO-pop phase. A marker
  travels with the final buffered sample in pop mode.
- Converts on an absolute rational sample clock, avoiding accumulated
  per-descriptor duration rounding. The configured `dac-rate` remains the
  existing model clock contract; this is not a complete I2S clock divider model.
- Renders the last valid DAC code as constant output while enabled and starved.
  These held frames do not load descriptors or increment conversion counts.
- Keeps real latched, coalescible interrupts. DMA does not wait for an ISR or
  interrupt acknowledgement. Delayed guest service can still lose callback
  multiplicity; the model does not invent a completion-count register.
- Discards future FIFO/cache/latch state on a peripheral reset. Host staging
  contains only already-rendered virtual history and is allowed to drain;
  clearing it would erase output that preceded reset. CPU-only reset still
  preserves the peripheral, and DPORT-held reset still blocks writes/restart.

Exact silicon AHB prefetch elasticity and subcycle DONE/TEOF timing have not
been physically measured. DONE is represented at completed bounded buffer
fetch; it is not arbitrarily delayed to the last analog sample. The EOF-mode
text does not establish an identical phase for every interrupt. The admitted
subset is high-byte U8 in 16-bit mono/simultaneous DAC input, not a general
multichannel I2S serializer.

Read-only QOM observations under `/machine/soc/i2s0` distinguish fetched input,
fresh conversions, conversion SHA-256, held frames, host staging drops and
latched-event counts. Lifetime totals/hash span guest peripheral resets so
channel recreation cannot conceal duplicate or missing input. Per-reset
conversion/hold counters, FIFO and latch state clear separately. These are
test observations, not emulated hardware registers.

## Exact controls

| Control | Result |
| --- | --- |
| 11 CPU-free FIFO/timeline cases | 178 checks pass: packing bounds, selected EOF phase, nonperiodic prefix, non-midpoint held tail, finite restart, cyclic/owner-check behavior, reset and prompt/deferred service. |
| Full U8 range at volume 50/100, mono/stereo, U8/S16, including 44.1-kHz stereo S16 | 9 cases / 54 checks pass, unchanged scalar tolerance of one output unit. TX stops exactly after the sweep; held tails have their own tests. |
| CPU/DPORT/full reset isolation | 19 checks pass. |
| Earlier DAC drain/IRQ/reset suite with explicit timeline mode | 6 cases / 89 checks pass, including exact fresh-conversion SHA and independent rendered prefix/held tail. Legacy payload-only mode remains available for old binaries. |
| Stock IDF, shift 3, `align=off,sleep=off` | Exact 15,120 fresh conversions and expected SHA; all three channel lifecycles pass. |
| Stock IDF, shift 3, `align=off,sleep=on` | Same fresh count/SHA and lifecycle result. |
| Stock IDF, no icount, two serial runs | Same fresh count/SHA and lifecycle result in both runs. |
| IDF6 MMIO regression | 274 checks pass. |
| SDSPI regression | 1,845 transfers and five invalid-property rejections pass. |
| Actual frozen game pending-DONE warm restart | Passes with fixed icount and original-launch no-icount; genuine SW_CPU_RESET, second DAC start/menu, no panic, unchanged inputs. |

For the 2,046-sample mono case, owner/DONE/TEOF remain absent at 89,886,621 ns
and appear at 89,886,622 ns, after 1,982 samples have left the FIFO. Pop-mode
EOF remains absent immediately before the last conversion and appears at
92,789,116 ns. By 200 ms, the capture has exactly 2,046 original samples
followed by 2,364 constant code-165 frames. These are exact synthetic model
clock checks, not measurements of physical silicon event cycles.

The stock driver fresh-data SHA-256 in every clock is
`5d057db83c9f3e096fb922ae4952d1b9dac9b407fe7b387bb2163b5c730951ee`.
The corresponding held-frame totals are 29,041 (fixed sleep off), 29,175
(sleep on), 29,191 and 29,151 (no icount). Rendered WAV lengths equal fresh
plus held counts: 44,161 / 44,295 / 44,311 / 44,271. The historical requirement
that this WAV contain only 15,120 frames is preserved as an explicit false
payload-only observation, not used to hide new conversions. Fresh count and
SHA must still match exactly; waveform repetition cannot pass as a held tail.

The actual game restart controls use the unchanged frozen application Flash
SHA-256 `0e6cd4ab403e571663499bc768096b057747d89fd2a0094de9216e1af91c6132`
and canonical SD SHA-256
`ef2bf57543fa1eb31fe0edfc5bcd8684961d98ce810b86030fef52607535efe0`.
They mask a genuine pending DONE and enter the actual restart routine through
the previously validated debugger harness. They run for 57.782 and 63.641 host
seconds and exit zero. They do not measure audio quality or guest throughput.

One initial timeline attempt is excluded: the harness assumed QTest could
advance time after TX/voice timers stopped. Upstream clock advancement requires
a pending virtual timer. The corrected harness uses a masked independent TIMG
alarm and rejects any non-advancing clock request; the model binary was unchanged.

## Consumer handover

The no-icount 16,222-versus-15,120 excess-conversion failure remains a recorded
failure of the earlier candidate, not an accepted application defect. The new
candidate passes the strict fresh-conversion oracle in two host-paced controls.
This does not establish every guest interrupt-service deadline under arbitrary
host stalls, or game-level continuity.

The caller separately observed actual DirectSound stale-ring waveform replay
after a finite input on baseline, even though its fresh mixer tap was finite.
That is a host-render observation, distinct from retained DAC voltage and from
the game producer. Its exact receipt is owned by the PowerManga chat at local
commit `667aedb36271ed24fcf6fac7c5f43fe5064b9f9a`. The next consumer controls
compare the new finite constant tail in that process-specific observer and
align game PCM against independent native QOA/XM references. A clean fresh tap
alone does not qualify actual host output. The original visible-menu WDT and
reported rasping remain open until those corresponding controls establish them.

All raw UART, game PCM/media, WAVs, private inputs and generated executables
remain local. Other paused chats and unrelated worktrees remain untouched.
