# GDMA descriptor-walk termination

## Confirmed source behavior

The shared implementation performs channel reads, channel writes and
memory-to-memory transfers synchronously in `hw/dma/esp_gdma.c`. C3/S3 register
adapters call the shared register writer directly. Its start/configuration
handlers enter the memory-transfer loop before returning from MMIO. The SPI
consumer in `hw/ssi/esp32c2_gpspi.c` also calls the channel helpers synchronously.
There is no scheduled continuation or independent stop check inside these walks.
The TCG MMIO-store path in `accel/tcg/cputlb.c` holds the BQL while dispatching
the device write, so an unreturned callback also delays other BQL users.

Source inspection confirmed that non-progressing descriptor cycles could keep
these calls from returning. Memory-to-memory OUT cycles could also continue
copying without reaching EOF. Additionally, the old memory-transfer chunk size
used whole descriptor sizes instead of their remaining capacity/data, allowing
the completion comparisons to be overshot for unequal fragments.

This establishes an emulator availability defect, without running a live hang or
constructing a guest payload. QEMU's documented TCG isolation limitation still
applies; this is not a code-execution finding or a cryptographic analysis.

## Fix and compatibility contract

- Channel helpers retain their requested byte-count contract. Their cycle
  tracker resets after useful progress, preserving productive ring buffers and
  finite chains containing empty descriptors.
- Memory-to-memory OUT must reach EOF. Revisiting an OUT descriptor before EOF
  now reports the existing OUT descriptor-error status. The IN walk rejects
  cycles without progress while retaining productive receive rings.
- Both directions use remaining bytes for partial memory transfers. Descriptor
  writeback failures use ordinary error handling instead of assertion checks.
- Tracking uses already-observed addresses, with no look-ahead guest reads,
  fixed descriptor-count cutoff or change to successful descriptor-history/EOF
  bookkeeping. A table is allocated lazily for multi-node walks and released on
  every return. Its memory cost is proportional to visited descriptor addresses.
- Error paths do not newly assert successful completion and use the
  existing raw/masked interrupt machinery. Register layouts, channel counts,
  peripheral selectors, reset defaults and clocks are unchanged.

Only the shared GDMA implementation changes. ESP32-C2/C3/S3 and the C5/C6/C61,
H2/H4 and P4 adapters keep their own mappings and initialization. Classic ESP32
does not instantiate this shared GDMA implementation; its existing SPI/I2S DMA
paths remain separate. Installed and consumer-pinned runtimes are not replaced.

## Regression method

`tests/unit/test-esp-gdma.c` includes the production walk functions with bounded
mock RAM, checked I/O counts and allocation-lifetime accounting. A regression
fails the test before it can hang. No malformed chain is sent to a live emulator.
Checks cover long acyclic lists; cycles and non-progress; useful peripheral and
receive rings; unequal fragments; zero-size requests; writeback faults; EOF,
owner, IRQ clear and reset behavior. The fixtures exercise the shared RAM-base
and channel-count geometries rather than claiming to emulate every chip.

```text
python -O -B tools/test_esp_gdma.py --build <configured-build> --cc <compiler> --output <fresh-output>
```

The runner records source/product hashes and runs the same production code at
`-O0` and `-O2`. Required calls and checks are always on. The Meson unit target
uses the same section/unwind isolation as the existing native RGB harness.

Existing live GDMA qtests are used for ordinary transfers, EOF, reachable
memory, bus errors and reset. Separate ESP32/C3/S3 regressions check surrounding
chip behavior. Build/test outputs belong in the ignored task directory, with
installed-runtime hashes checked against their pre-task inventory.

## Validation on 2026-12-30

Passed against fresh Windows Xtensa/RISC-V builds with GCC 16.1.0 and `-Werror`:

- Native GDMA tests: 19,875 always-on checks at each of `-O0` and `-O2`, driven
  by Python `-O`. Temporary tracking tables were accounted for across success,
  cycle rejection, late writeback faults and reset checks.
- Meson unit targets `test-esp-gdma` and `test-esp-rgb`: both passed.
- Three existing C3 GDMA cases (EOF, bus error, reset/start) and three S3 cases
  (EOF, PSRAM, reachability): all six executed and passed.
- Existing shared SPI/SD and I2C routing/snapshot checks on C2/C3, plus classic
  ESP32 dual SPI and legacy CYD checks: passed.
- Existing ESP32 clock/IRQ/core-release and core/system-reset checks, C2/C3
  ISA/IRQ checks across reset, and S3 two-vCPU/64-remap checks: passed.
- RGB native checks and normal rendering/reset on ESP32/S3: passed.
- All 28 installed runtime files and both executables from the prior RGB
  validation retained their pre-task hashes.

Artifacts are under `.build/gdma-walk-fix-20261230/`. Initial integration startup
failed before DMA because the generated `qemu-bundle` relocation path resolved
to the bundle directory itself with this long Windows build prefix. The bundle
was retained as `qemu-bundle-validation-saved` inside the private build, with
explicit ROM paths/working directories used for validation. Shared relocation
code and installed runtimes were not changed. Local Unix-socket qtests required
execution outside the sandbox.

For this runner, `-p` parent-suite selections produced `1..0`. Exact leaf paths
such as `/riscv32/esp/gdma/esp32c3/eof` and
`/xtensa/esp/gdma/esp32s3/eof` were used, with executed case counts checked.
Empty filtered runs and startup failures are not counted as passing tests.

The fix does not impose a host-time budget on long finite transfers or add
asynchronous DMA scheduling. Native fixtures are not physical-silicon tests,
and malformed descriptors were not run on an installed emulator.
