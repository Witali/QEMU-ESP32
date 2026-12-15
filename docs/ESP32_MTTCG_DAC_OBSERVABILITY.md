# Frozen b9 MTTCG and DAC observations

Source-only review, 12 December 2026. Executable SHA256 is
`b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf`, bound by
the retained build qualification to source
`204c719d65cdc8892dcbd2143a9d217d89a6c104`. The binary was rehashed and its PE
header read as AMD64; it was not executed. The [receipt](validation/esp32-mttcg-dac-observability-20261212.json)
pins exact Git blobs and source-byte hashes. No compiler, test, emulator,
observer, device or audio process was started. No model, test, SDK, default or
installed file is changed; original SPI failures and all playback gates remain.

## MTTCG is supported, and is the no-icount default

At the pinned revision:

| Source anchor | Meaning |
| --- | --- |
| `configs/targets/xtensa-softmmu.mak:2` | `TARGET_SUPPORTS_MTTCG=y`. |
| `target/xtensa/cpu-param.h:21` | The required guest memory-ordering definition exists. |
| `accel/tcg/tcg-all.c:71-81` | Default multi-threading is enabled unless icount is enabled or the guest is oversized. The 32-bit Xtensa target is not oversized on this AMD64 host. |
| `accel/tcg/tcg-all.c:137-157` | Explicit `thread=multi` is accepted without icount; icount/oversized combinations are rejected. Explicit `thread=single` overrides the default. |
| `accel/tcg/tcg-accel-ops.c:199-215`, `tcg-accel-ops-mttcg.c:133-147` | The chosen multi mode starts one thread per vCPU; icount uses the separate single-thread path. |

No ESP32 board-source override requiring single TCG was found. Thus an explicit
`-accel tcg,thread=multi -smp 2` without icount is source-supported, not a newly
validated performance fix. Existing ordinary launches that omit both icount
and an explicit single-thread override already select multi under this contract.
The application owner independently reported checking all four retained
fine-HUD launch records for those conditions. That is an owner-reported argv
check, not a new runtime thread observation or proof that every ESP32 device
is race-free. Do not propose a redundant "enable multi" experiment, relabel
the old ordinary cases single-TCG, or alter the fixed-icount controls.

## Existing read-only DAC QOM properties

Device path: **`/machine/soc/i2s0`**. The board creates `soc` and its `i2s0`
child in `hw/xtensa/esp32.c:925,675`; property definitions are in
`hw/audio/esp32_i2s_dac.c:571-596`. Existing consumer:
`tools/test_esp32_dac_timeline.py:24-34`. For example:

```json
{"execute":"qom-get","arguments":{"path":"/machine/soc/i2s0","property":"converted-samples-total"}}
```

| Exact property | What it observes and does not prove |
| --- | --- |
| `converted-samples`, `converted-samples-total` | FIFO-pop conversions, including every cyclic/replayed descriptor sample. They do not identify unique newly supplied PCM. |
| `converted-pcm-sha256-total` | SHA256 of ordered raw U8 conversion values, before volume/mixing. Includes cyclic replay, excludes rendered holds. It is cumulative, not a per-window waveform or subtractable hash. |
| `held-frames`, `held-frames-total` | Enabled sample-clock intervals without a FIFO sample after a valid code exists. Excludes pre-first-code absence and disabled time; repeated waveform data is still a conversion, not a hold. |
| `fetched-samples-total` | High bytes fetched from the configured 16-bit DMA words into FIFO. Re-reading the same descriptor counts again. |
| `done-events-total` | Descriptor-buffer fetch completions, before the last buffered sample necessarily leaves FIFO. |
| `eof-events-total` | Marked EOF generated at the selected FIFO-push or FIFO-pop phase. |
| `teof-events-total` | Terminal descriptor link with `next=0`. A cyclic link is not terminal. |
| `voice-input-frames-total` | U8 frames accepted by `AUD_write`, including conversions and held codes. Not physical endpoint delivery. |
| `host-dropped-frames-total` | Overflow losses in model host staging; may contain conversions or holds. Zero does not qualify later mixer/backend/device continuity. |
| `fifo-samples`, `fifo-capacity` | Current buffer occupancy/capacity, not a history of inputs. |
| `last-dac-code`, `last-code-valid` | Last consumed U8 code and its validity, not a waveform history. |

Configuration properties `sample-rate`, `volume` and `audiodev` are separate
from those observations. Conversions/hash can advance with muted output;
they do not establish audibility. The machine supplies the configured DAC rate;
these counters do not calibrate a physical I2S clock divider.

Event totals count generation even while the corresponding RAW bit is already
latched. They are not ISR deliveries or serviced driver callbacks, and carry
no event timestamps. There is **no replay-specific or fresh-submission identity
counter**. Descriptor owner checking/writeback does not establish sample novelty.

`converted-samples` and `held-frames` clear in the device-reset function;
lifetime totals/hash survive peripheral/device resets and guest channel
recreation in the same object/VM. Creating a new QEMU device/VM starts them anew.
A plain TX stop/start is not that device reset. FIFO samples discarded by reset
remain included in lifetime fetched totals, so fetched minus converted need
not equal the current FIFO occupancy across resets.

Source anchors: descriptor fetch/FIFO/completion `:120-194`; conversion/hash and
holds `:239-303`; voice staging `:79-108,305-326`; device reset `:452-478`;
hash getter `:538-548`. The configured subset consumes the high byte of each
16-bit input word; this is not general multichannel I2S framing.

## Readback and waveform limits

QOM pointer/hash getters do **not** call `advance`. They expose the last
timer/MMIO/audio update, not necessarily current sample-clock time. Several
`qom-get` commands do not form an atomic combined snapshot. No fixed freshness
bound under arbitrary host stalls is established.

MMIO reads do call `advance` (`esp32_i2s_dac.c:336-349`). I2S0 base is
`0x3ff4f000`; existing readbacks include RAW `+0x0c`, ST `+0x10`, ENA `+0x14`,
OUT_LINK `+0x30`, and last marked EOF descriptor `+0x38`. These are latched state,
not a queue/history. START/STOP are consumed command bits (`:413-435`). Such a
read is not equivalent to an inert QOM observation.

For a later separately admitted continuity probe, use a known nonperiodic
expected conversion stream, exact count and full-prefix SHA, with intentional
cyclic repeats declared separately. Check held output with its own value/time
oracle. Existing HMP `wavcapture` can observe the configured audiodev's mixer
stream (`hmp-commands.hx:768-775`); that includes holds, volume and resampling,
so use the correct independent scalar PCM reference. It is not raw DMA or
actual host-process/speaker output. No new capture is performed here.

Counts alone cannot prove uniqueness, uninterrupted output or event latency.
Even a matching repeated waveform cannot identify submission provenance.
The cumulative hash cannot isolate an arbitrary menu interval unless its
preceding expected prefix is known. There is no exposed sample array, waveform
history or per-conversion timestamp. Event latency needs an independently
timestamped acceptance boundary and identifiable PCM onset; send/receive times
and before/after counters provide brackets only. Keep those brackets separate
from PMFRAMECPU boundaries and from downstream audio buffering. These limits
do not change any exact PCM, 28-ms, 60-percent or continuity acceptance gate.

Inspect any anchor with
`git show 204c719d65cdc8892dcbd2143a9d217d89a6c104:<path>`.
