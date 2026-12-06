# ESP32 synchronous DAC underrun contract, 2026-12-06

Status: **active normal-playback diagnosis**. The earlier fixed-clock
qualification remains valid in its recorded scope. The later isolated
[bounded-FIFO correction and qualification](ESP32_DAC_FIFO_TIMING.md), source
`204c719d65cdc8892dcbd2143a9d217d89a6c104`, now passes the exact fresh-data
oracle with fixed, paced-icount and no-icount clocks. Game/actual-host playback
consumer gates remain active. The pre-change baseline `18ca21a4...` and earlier
candidate `ea85cbf5...` executables and their failed result remain preserved.

## Configured output contract

The frozen application uses stock IDF 6.1.1 synchronous `dac_continuous_write`,
one DAC channel, simultaneous mode and high-byte U8 data. Its documented
contract is to convert submitted data once and retain the final conversion
voltage when input ends. A retained code is constant output, not a repeating
audio block and not unconditional midpoint substitution. Explicit cyclic
writing has a separate repeating-data contract.

Primary references:

- [ESP-IDF v6.1.1 DAC guide](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32/api-reference/peripherals/dac.html), normal synchronous and cyclic writing.
- Frozen SDK `components/esp_driver_dac/include/driver/dac_continuous.h:138`
  and `docs/en/api-reference/peripherals/dac.rst:43` state the same contract.
- [ESP32 TRM v5.9](https://documentation.espressif.com/esp32_technical_reference_manual_en.pdf), sections below; checked on 2026-12-06. Search-index snippets sometimes identify v5.7, but the opened document identifies v5.9.

The last-code rule applies to enabled synchronous output after valid data.
Startup before any conversion, explicit disable/reset, other DAC modes and
external amplifier/coupling behavior are separate cases.

## Separate hardware and software layers

| Layer | Established fact | Limit of the finding |
| --- | --- | --- |
| DMA chain | TRM section 22.6.2 associates TOTAL_EOF with exhausted transmitting links. | Link exhaustion is not by itself proof that the physical output FIFO is empty. |
| TX FIFO | TRM section 22.1 specifies 64 words of 32 bits; section 22.4.3 separates storage-to-FIFO and FIFO-to-output. | Prefetch elasticity and the exact DONE phase still need to be bounded. |
| Serializer | TRM section 22.4.6 describes retaining/repeating the final channel-data frame on empty. CONF1.TX_STOP_EN can stop clocks on empty (register 22.28). | A channel-data frame is not an arbitrary DMA waveform buffer. |
| EOF timing | LC_CONF.OUT_EOF_MODE selects FIFO push versus pop for EOF (register 22.24). | The text names EOF; it does not establish the same timing rule for DONE or TOTAL_EOF. |
| DAC output | The configured synchronous API holds the final converted voltage. | This does not authorize replaying previously accepted PCM or replacing the code with 128. |

## Frozen stock-driver behavior

SDK anchors are relative to the exact v6.1.1 tree retained by the caller:

- `components/esp_driver_dac/esp32/dac_dma.c:50`: the ISR reads masked status,
  clears that latched snapshot, calls DONE once if present, then TEOF once.
- `dac_dma.c:216`: start enables DONE and TEOF, starts TX and sets
  OUT_EOF_MODE to one. The DAC path does not call `i2s_ll_tx_stop_on_fifo_empty`.
- `components/esp_driver_dac/dac_continuous.c:137`: DONE queues one descriptor
  index and advances `cur_index` once. It does not recover a completion count
  from a hardware counter.
- `dac_continuous.c:163`: TEOF checks the link near that index under `dma_lock`
  and either starts another descriptor or marks DMA stopped.
- `dac_continuous.c:776`: synchronous write initializes the free queue/index,
  loads a descriptor, terminates its link and starts DMA. Further writes append
  links and restart when `dma_running` is false.

Inference: several physical completions latched before one ISR can leave this
bookkeeping behind the consumed chain. That is distinct from the documented
last-code behavior. It does not yet prove whether the observed coalescing is a
hardware-valid producer/interrupt-service failure or an emulator phase error.
Waiting for every IRQ acknowledgement in the model would invent backpressure
unless a separate hardware requirement establishes it.

## Current model and host renderer

QEMU source checkpoint `04678965a36e5ef924f8c487d40d8b73aebcc37c`:

- `hw/audio/esp32_i2s_dac.c:135` reads a whole descriptor into a software audio
  queue, writes owner back, sets DONE and possibly EOF/TEOF in one timer call.
  The first call is scheduled one virtual nanosecond after START. Subsequent
  calls use descriptor sample durations.
- `esp32_i2s_dac.c:67` parks an exhausted chain while retaining an active audio
  voice for drain. The callback at line 93 writes only queued samples and then
  stops supplying data. There is no separately tracked physical FIFO drain or
  explicit held-DAC-code output timeline.
- The 65,536-byte software audio queue is host staging, not evidence of a
  physical FIFO of that capacity. Model queueing, DMA fetch completion and
  conversion/output must not be treated as one event merely because existing
  finite-PCM tests count the right bytes.

`audio/dsoundaudio.c:408` starts a looping host buffer. Its cursor/free-space
calculation is at line 430. `audio/audio.c:1218` skips writes when no mixed
frames are live; the capture tap at line 1240 receives newly processed batches.
Thus stale DirectSound ring replay and hardware last-code retention are
different phenomena. A clean HMP tap cannot alone establish the audible host
stream during an underrun. No speaker/device experiment was run for this report.

## Next discriminating controls

1. **CPU-free phase map:** use finite, word-aligned descriptors containing
   nonperiodic PCM with a distinct non-midpoint terminal code. Sweep descriptor
   lengths, marked/unmarked EOF and OUT_EOF_MODE. Record exact virtual times for
   owner writeback, DONE, EOF, TOTAL_EOF, PARK and delivered PCM. Include a long
   descriptor larger than the documented FIFO. This removes firmware and host
   scheduling from the initial event-phase comparison; it does not by itself
   establish undocumented prefetch timing.
2. **Service interval isolation:** run the same short finite chain with each
   completion serviced separately, then with multiple completions left latched.
   Keep data and virtual output rate identical. Check whether differences first
   appear in model completion timing, driver index/restart choice or host output.
   Do not change IRQ semantics to make the counts pass.
3. **Stock-driver tagged data:** retain the stock driver but use distinguishable
   synthetic descriptor data and bounded event/index observation, comparing
   fixed-icount and host-paced runs. Separate newly accepted/converted samples
   from any constant held-code interval in the output timeline. The existing
   exact 15,120-sample input/order oracle remains intact.
4. **Host boundary:** only after the virtual contract is established, compare
   the intended per-channel DAC-code timeline with the actual backend behavior.
   A last-code renderer must not count retained output as another DMA conversion
   or turn finite synchronous data into an implicit cyclic buffer.

## Pre-change phase-map result

The released-slot recorder ran 18 cases on each unchanged executable. The
[source-bound receipt](validation/dac-phase-map-20261206.json) preserves the
event maps and original failed lifecycle oracle. Both builds have identical
event maps: owner writeback, DONE, marked EOF, TOTAL_EOF and PARK appear at
virtual time 1 ns even for 2,046 samples, with either EOF mode. Each capture
retains the submitted PCM length/order and the non-midpoint terminal code.
FIFO-empty signaling and a held-output timeline are not demonstrated by that
payload-only capture.

The recorder's baseline transfer/order reference explicitly uses its known
midpoint 127; candidate uses 128. An independent centered-PCM comparison still
fails baseline by 256 S16 units and passes candidate exactly. This transport
diagnostic does not qualify the baseline converter or waive its negative
full-range test.

Within the documented FIFO-only envelope, even a generous capacity of 128
packed 16-bit samples requires about 86.984 ms of output before accepting the
rest of this long buffer; complete output takes 92.789 ms. The observed
FIFO-pop-mode EOF at 1 ns is outside that envelope. Undocumented AHB prefetch
and exact DONE/TEOF phases remain separate unknowns; this finding does not
justify assigning every interrupt an arbitrary end-of-audio delay.

For two 64-sample descriptors, prompt service observes two DONE events. Deferred
service observes one latched DONE with TEOF. Applying the frozen driver's index
rule predicts a clean stop versus a restart of descriptor 1, respectively.
That consequence is explicitly an inference; the dummy CPUs did not run IDF.
Transition observations after the first event use at most 1-ms polling, not
cycle-accurate timestamps.

The next correction must model bounded FIFO backpressure, distinguish link and
FIFO completion, honor EOF phase selection and retain the final valid DAC code.
Hardware coalescing must remain possible. New conversions and rendered held
intervals need separate counters/oracles: constant held output cannot excuse
replayed waveform samples. Existing binary hashes, raw failures and fixed-clock
receipts are preserved. No physical board, installed replacement, implementation
merge or push is authorized by this report.
