# ESP32 SDSPI virtual-time timing

## Scope and defaults

The existing `sdspi=on` attaches an SD card to SPI3, GPIO5 CS. Before this
change, SPI transfers and SD read tokens were synchronous. `input-delay-ns`
only compensates input sampling clocks; it is not card-media latency.

All new timing defaults are disabled. SPI0/SPI1 Flash, SPI2 LCD, existing
yoRadio paths and the normal legacy board configuration keep their defaults.
The optional model uses `QEMU_CLOCK_VIRTUAL`; it has no host sleeps or host
wall-clock reads. It is a deterministic device timing model, not a CPU-cycle
model or a calibrated physical card.

## Options

Enable SPI3 wire timing with `-M esp32,sdspi=on,sdspi-timing=on`.
`sdspi-timing` also works for a modular card attached to SPI3. Other classic
ESP32 SPI controllers have the `wire-timing` device property, disabled by
default; the qualified machine option targets SPI3 only.

| `ssi-sd` property | Default | Meaning |
| --- | --- | --- |
| `read-latency-ns` | 0 | Access time before the first non-sequential CMD17/CMD18 block |
| `sequential-read-latency-ns` | 0 | Access time when the next block immediately follows the previous block |
| `read-jitter-ns` | 0 | Add an integer in `[0, value]` to each prepared block |
| `read-tail-ns` | 0 | Extra time for a selected tail event |
| `read-tail-ppm` | 0 | Tail-event threshold per million, from 0 to 1,000,000 |
| `latency-seed` | 1 | Initial 32-bit deterministic generator state |

Each time component is limited to 1,000,000,000 ns; combined access delay is
bounded by `base + jitter + tail`, at most three seconds. Large stress values
can exceed the guest SD-driver timeout. Jitter uses the specified 32-bit LCG
`state = state*1664525 + 1013904223` modulo 2^32, then modulo `jitter+1`.
When enabled, a second draw modulo 1,000,000 selects the tail. This is a bounded
synthetic distribution, with modulo bias; it is not a measured card distribution.
Device reset reseeds it. CMD0 clears sequential history. A speculative next
CMD18 block consumes a draw even if CMD12 subsequently cancels it.

Sequential history tracks emitted read tokens, including across separate
CMD17 commands. CMD58 supplies the card's byte/block addressing mode. CMD18
prepares each following 512-byte block separately, and CMD12 is accepted while
waiting. Error responses and metadata-register reads do not incur sector access
time. Write/erase/program busy latency is outside this read model.

## SPI frequency and completion

The modeled APB source is fixed at 80 MHz, matching the existing classic ESP32
SPI source assumption. Every USER transfer reads the current `SPI_CLOCK`:

```
divider = CLK_EQU_SYSCLK ? 1 : (CLKDIV_PRE+1)*(CLKCNT_N+1)
frequency = 80,000,000 / divider
duration_ns = ceil(clocks * divider * 1,000,000,000 / 80,000,000)
```

Clocks include enabled command, address and dummy phases and actual programmed
MOSI/MISO bit lengths. Full duplex uses `max(tx_bits, rx_bits)`; half duplex
uses their sum. Thus the 512-byte data phase takes 409.6 / 204.8 / 102.4 / 51.2
microseconds at 10 / 20 / 40 / 80 MHz. Unusual divider settings are supported.
Dynamic APB changes, multi-lane waveforms and analog input margins are not modeled.

The controller retains CMD busy, clears TRANS_DONE and lowers its interrupt
until the virtual timer deadline. At that deadline, it performs the atomic SSI
transaction, updates FIFO/RX DMA and descriptor ownership, clears CMD, and
raises TRANS_DONE/IRQ if enabled. Writes to transfer registers while busy are
ignored and logged; interrupt enable/clear remains writable. Device reset
cancels a pending transaction. Legacy built-in Flash commands stay synchronous.

SSI processes the bytes of one transaction atomically at its completion time.
Read readiness is therefore sampled at transaction boundaries, rather than
at individual wire edges. A transaction spanning a readiness deadline can
return its token in that completed transaction; readiness may differ from a
per-byte waveform by up to that transaction's wire duration. The tests use
single-byte token polling to bound this to 400 ns at 20 MHz. The access clock
starts when the command's containing SSI transaction completes, or when the
preceding CMD18 block CRC transaction completes. Response/token protocol bytes
still consume their ordinary wire clocks. This timing resolution must be
considered when configuring large command-plus-poll transfers.

## PowerManga invocation

Use the native ESP-IDF SDSPI/FatFS firmware path, not Xtensa SIMCALL/semihosted
FILE reads. Host-backed FILE reads bypass the SPI controller and SD timing.
Keep the production physical-card setting at the established 20 MHz until
separately measured on hardware. QEMU timing automatically follows whatever
frequency the guest actually programs; a command-line label alone cannot
change the guest's SPI speed.

Example synthetic profile (assumptions, not hardware calibration):

```powershell
C:/Work/QEMU-ESP32/bin/qemu-system-xtensa-sdspi.exe `
  -M esp32,sdspi=on,sdspi-timing=on,audiodev=quiet `
  -accel tcg,thread=single -icount shift=3,align=off,sleep=off `
  -L C:/Work/QEMU-ESP32/share/qemu `
  -drive file=firmware.bin,if=mtd,format=raw,snapshot=on `
  -drive file=game-only-fat.img,if=sd,format=raw,snapshot=on `
  -global driver=ssi-sd,property=read-latency-ns,value=120000 `
  -global driver=ssi-sd,property=sequential-read-latency-ns,value=30000 `
  -global driver=ssi-sd,property=read-jitter-ns,value=10000 `
  -global driver=ssi-sd,property=read-tail-ns,value=200000 `
  -global driver=ssi-sd,property=read-tail-ppm,value=100000 `
  -global driver=ssi-sd,property=latency-seed,value=7 `
  -nic none -audiodev none,id=quiet -display none -serial stdio -monitor none
```

Add the application's LCD/audio/network options as needed; they are outside
the isolated timing fixture. The separately named executable preserves the
standard installed binary while an existing client test is running; the same
validated new binary is also in `build/qemu-system-xtensa.exe`.
`input-delay-ns`, if separately required for a
Flash image, must use the full global syntax
`driver=ssi.esp32.spi,property=input-delay-ns,value=25`.
To select compatibility behavior, omit `sdspi-timing` and all latency globals.
To test wire cost alone, enable `sdspi-timing` and omit the SD latency globals.

## Reproduction and evidence

Build a native Windows QEMU from this source using the existing MSYS2 workflow,
then run from the repository root with an ESP-IDF Python interpreter:

```powershell
python tools/test_esp32_sdspi_latency.py --qemu build/qemu-system-xtensa.exe `
  --rom-dir pc-bios --out .build/sdspi-qtest
./tools/build_sdspi_fixture.ps1 -IdfPath <ESP-IDF-6.1.1> `
  -IdfToolsPath <installed-idf-tools> -Output .build/sdspi-guest
python tools/run_sdspi_fixture.py --qemu build/qemu-system-xtensa.exe `
  --rom-dir pc-bios --guest-build .build/sdspi-guest `
  --out .build/sdspi-fixed --profile fixed
```

Every output directory must be fresh. The fixture generator creates a public,
deterministic 16 MiB FAT16 medium containing only `TIMING.BIN` (65,536 synthetic
bytes); there are no device backups, credentials, private logs or game assets.
Each report binds the native executable, model sources, test source, medium
and guest artifacts with SHA-256. The guest mounts real SDSPI+FAT, verifies
every byte and SHA-256 at each speed, then measures 128 sequential and 128
random raw one-sector reads using `esp_timer_get_time`. The raw operations
separate media access from FatFS caching. The stock IDF SDSPI host uses polling
for command/token transfers and interrupt-driven `spi_device_transmit` for data.
UART sample output is deferred until after each measurement group.

The guest negotiates at at most 20 MHz, then explicitly forces and verifies
controller clocks 10/20/40/80 MHz. The 40/80 MHz cases qualify emulator behavior
only. No 80 MHz physical-card test has been performed. SPI2 and SPI3 can both
generate 80 MHz; pin routing, input delays, card limits and signal integrity
determine practical physical read speeds. See the official
[ESP32 SPI master guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/spi_master.html#gpio-matrix-and-io-mux).

See `validation/sdspi-timing-20261204.json` for mean/P95/P99/max, sample counts,
source digests and the regression checks. Percentiles use nearest rank. The
`main_integration` section records the final merged native rebuild, repeated
QTest/guest tests and Flash/LCD/SD regressions, and installed-runtime status.
The validated executable is available at `build/qemu-system-xtensa.exe`.
QTest checks exact programmed deadlines (including deadline-minus-one), IRQ,
PIO/DMA visibility, ownership, frequency scaling, fractional rounding,
half/full duplex, busy-write isolation, CMD17, CMD18 and CMD12 during latency.

Use fixed `icount` with single-threaded TCG for comparison. Even then guest
microsecond samples can vary slightly with timer/interrupt alignment; the
seeded access schedule itself is exact in QTest. `shift=3` means eight virtual
nanoseconds per instruction, not 240 MHz CPU-cycle fidelity. `shift=auto` and
normal TCG are unsuitable for reproducible performance comparisons. In normal
TCG, QEMU virtual time follows host execution and scheduling, so timer delivery
can overshoot substantially despite using the same device deadlines. Refer to
[QEMU icount](https://www.qemu.org/docs/master/devel/tcg-icount.html).
Full-machine migration/snapshot-resume of pending timed SPI transfers is not
qualified; the existing ESP32 SPI controller has no migration state. The SD
adapter preserves its timing state in an optional VMState subsection.

## Physical calibration still required

The observed application FILE-call duration of roughly 744 microseconds mixes
FatFS, seek/cache/driver and CPU costs. It must not be assigned to every card
sector. This profile's 120/30 microsecond access times, jitter and tails are
illustrative, not inferred from that application number. Future hardware work
must record sector-level command-to-token latency, block wire time at measured
SCK, sequential/random and multi-block distributions, cache state, and driver
overheads separately. SD operation at 40/80 MHz needs its own physical
qualification. No physical flashing or device reading is part of these tests.
