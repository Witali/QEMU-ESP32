# Hybrid menu audio diagnosis checkpoint, 2026-12-05

Historical pause snapshot. The human resumed this task on 2026-12-06;
[the subsequent validation report](ESP32_HYBRID_MENU_AUDIO_VALIDATION.md)
supersedes the paused/unfinished status below.

**Paused at the human's explicit request.** No further experiments, builds,
fixes or publication may begin until an explicit resume. All owned QEMU and
compiler processes have finished. Other paused chats and worktrees were not
resumed. No hardware, installed executable, visible playback, merge or push
was used.

## Frozen scope

Baseline QEMU SHA-256:
`18ca21a449509ea9254739ec0260a88d845a9f17b2e7dd10dd82b9c10c09f19e`.
The source baseline is `e0f979639a` on main; the original audio candidate is
documented in `ESP32_DAC_DIAGNOSIS.md`. Firmware source is the caller's frozen
`146b23b568d15f3b752305e8d2067f440c25f4c0` application checkpoint.
Private firmware, media, native PCM and raw logs remain local and excluded.

## Completed controls

- CPU-free RAM descriptors delivered all 1,024 samples in every full-byte-range
  case: volume 50/100, mono/stereo, U8/S16 output at 22,050 Hz.
- Mono U8 at volume 100 maps input 63 to 255 instead of the negative rail.
  Mono U8 at volume 50 also wraps input zero to 255. The generic integer
  mixer uses unsigned midpoint 127, then sums identical L/R for mono output.
- At volume 100, input 255 becomes negative full scale even through stereo
  S16. Its intermediate +2^31 multiplied by nominal unity gain overflows the
  signed 64-bit product. This is a confirmed generic endpoint defect.
- The stationary menu's full-gain input range is 17..239, so the byte-255
  defect does not explain that menu symptom by itself.
- An unchanged-firmware headless WAV run used the actual DirectSound-default
  conversion format: 44,100 Hz, stereo, S16. It completed 48.015 host seconds,
  including 20 menu seconds, exited zero and had no firmware panic. The WAV
  contains 2,019,778 frames; firmware, media and executable hashes stayed exact.
- The final eight seconds have identical L/R and no rail samples. All 176,400
  decimated samples match full-gain native menu PCM at source offset 833,489.
  All 352,800 full-rate frames agree with scalar linear interpolation within
  one S16 unit. There are no source skips in this interval. The only recorded
  audio timer delay is 32 ms near startup.
- Synthetic circular DMA generated a real masked DONE. A DPORT reset bit 4
  pulse at 0x3ff000c4 left TX, pending DONE and the DMA link unchanged, as did
  CPU-only reset. Full system reset cleared them. DPORT readback was zero.
  Stock IDF 6.1.1 `esp_restart_noos` explicitly pulses this I2S0 peripheral reset
  before CPU restart; QEMU ignores the register. CPU-only reset alone should
  preserve peripherals, so resetting I2S on every CPU reset is not the fix.

## Retained unfinished implementation

Task worktree: `.worktree/hybrid-menu-audio`, branch `codex/hybrid-menu-audio`.
Uncommitted edits correct the integer unsigned midpoint, add DPORT I2S0 reset
readback/signalling, wire the signal to I2S, and hold that device reset while
asserted. `tools/test_esp32_dac_pcm.py` is a new **unrun** full-range regression.
No reset regression has yet been added. The implementation is not qualified.

An isolated incremental executable compiled and linked successfully, using
four new objects and retained base objects. SHA-256:
`f1882a5faea235eadef16a0be39a1dfe000ca7225de82cc77fde3e9f36110022`.
It is under the task's ignored `.build/native`; its complete local provenance
records source, compiler commands and link-input hashes. It has **not been run**.
No installed or caller executable was replaced.

Local ignored diagnostics are under `.tmp/hybrid-audio-20261205` in the main
worktree. The completed baseline matrix is `pcm-1796504984470872700`, reset
control `pcm-1796505094454450200`, and firmware capture
`capture-1796505034141891200`. The latter includes `pcm-comparison.json`.

## Unresolved

The human describes rasping/distortion. The mono-WAV spikes and generic PCM
endpoint bug are not an acoustic diagnosis of DirectSound. No live DirectSound
device or SDL rendering control was run. Host scheduling under that visible
launch and the first interrupt-WDT panic remain unclassified. The matched
headless interval rejects underfeeding only for its own observed scope.
The missing DPORT reset path is established independently, but application
warm-restart and post-fix controls remain outstanding. Resume requires explicit
human instruction; no acceptance or continuous-audio guarantee is implied.
