# ESP32 cycle mode on PowerManga LZ4

20 December 2026, Windows x64. [Numeric samples and input hashes](validation/esp32-cycle-lz4-20261220.json)
cover one boot per completed configuration and group 0 of 596. This is a
short application check of the [estimated-cycle clock](ESP32_CYCLE_TIMING.md).

## Host time

| Build and vCPU threads | Continue to stop, s | Data phase, s | Simulated session, s | Host seconds per simulated second |
| --- | ---: | ---: | ---: | ---: |
| d8ed7d58de, one | 167.549 | 49.450 | 4.224 | 39.67 |
| 5d751c9e13, one | 16.765 | 5.232 | 4.227 | 3.97 |
| 5d751c9e13, two | 26.775 | 9.522 | 4.225 | 6.34 |

Host time starts at QMP continue and includes boot, protocol, firmware
checks, group transfer and reporting through QMP stop. VM creation and quit
are excluded. Data phase begins at CODEC_DATA_READY and ends after the
validated CODEC_CASE_DONE. The earlier two-thread attempt stopped near the
five-minute limit after two of six directed checks. It has no complete time.
These single observations do not estimate run-to-run variability.

Allowing the only runnable core to continue to a checked event boundary
reduced the one-thread host time by a factor of 9.99. Both final sessions
retired over 443 million instructions in solo dispatches. The workload
pins decoding to APP. Neither session recorded a paired instruction or
memory pair. The two-thread run took 1.60 times as long and recorded
4,729,630 APP handoffs. There is little opportunity here to offset worker
coordination with useful parallel execution. These counters do not
isolate the time spent on handoffs. Further speed work should profile
the instruction issue path and the remaining cross-thread dispatches.

## Guest timing against recorded hardware

Each mean uses the sum of three rows of eight calls divided by 24. Both
optimized modes matched on every field of all 18 firmware rows. The values
below measure decoding inside the firmware. The board column comes from
the earlier physical run with interrupts enabled at 240 MHz.

| Decoder | Board, µs per call | One thread, µs | Two threads, µs | Model error |
| --- | ---: | ---: | ---: | ---: |
| original_c | 476.375 | 397.708 | 397.708 | −16.51% |
| literals_c | 419.917 | 354.250 | 354.250 | −15.64% |
| short_c | 355.250 | 308.250 | 308.250 | −13.23% |
| compact_c | 306.375 | 272.875 | 272.875 | −10.93% |
| short_asm | 275.375 | 245.875 | 245.875 | −10.71% |
| compact_asm | 221.208 | 203.375 | 203.375 | −8.06% |

All six ranked in the same order. The 144 measured calls took 49,308 µs
and 11,813,774 cycles on hardware. Both final modes reported 42,776 µs
and 10,255,700 cycles, lower by 13.25% and 13.19% respectively. Microsecond
and cycle counters have distinct read windows. The previous single-thread
build differed in one field, one more cycle for original_c in round 2
(zero-based). The cause is unresolved. The whole-session virtual times
also vary slightly with asynchronous input and stop timing.

The v1 model still has flat fetch costs. It needs independent measurements
of cache, branches and dependent loads before calibration. The varying
errors across decoders make a single global scale factor a poor fit.

## Scope and checks

* PowerManga sources at `3081c906ef`, under `research/lp4v-target`. The
  recorded board data are `lz4-six-20261220/RESULT.json` and `rows.csv`
  from `2f72989a46`. No new device access was involved.
* The QEMU build uses the same target app as the retained PowerManga
  six-decoder QEMU run. Hardware and virtual ELFs have different wrappers.
  QEMU declares PERFMON unavailable. All six corresponding decoder symbols
  had equal sizes (457, 493, 497, 701, 266 and 255 bytes). The only byte
  differences were two L32R a8 displacement fields per symbol. Resolving
  the literals in each ELF gave ROM memcpy at `0x4000c2c8` in every case.
* Boot the stock loader, partition table and app at offsets 0x1000,
  0x8000 and 0x10000 in a 4 MiB snapshot MTD using the project ROMs.
  Use `-M esp32,cycle-timing=on -smp 2` and select
  `-accel tcg,thread=single` or `-accel tcg,thread=multi`. Keep the
  real-time cap off and the branch's paced UART. QMP verified one or two
  vCPU thread IDs. Each finished VM quit with exit zero and no descendants.
  Input hashes were verified again on exit.
* The local controller uses the PowerManga `qemu_graphics.py` transport
  and `graphics_lz4_six_wire.py` validators over loopback. Check the
  build, ELF, dataset, baud handshake to 460800 and all six target
  CODEC_CHECK records (5,974 calls each). Check the declared APP core,
  frequency, IRQ state and run shape. Send the dataset header and first
  record only. Slot 1 expands 4,523 bytes to 8,171 bytes. Require the
  record CRC, firmware byte and guard checks, three complete rounds and
  the 144-call group acknowledgment before stopping. There is no full
  corpus footer for this prefix. The private controller, assets, firmware
  and UART logs stay outside this repository's tracked files.
