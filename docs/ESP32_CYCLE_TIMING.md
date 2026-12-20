# Classic ESP32 estimated-cycle clock

Experimental, 20 December 2026. See the
[instruction coverage and DRAM scheduling](ESP32_CYCLE_PARALLEL.md) and
[shared-word synchronization and measurements](ESP32_CYCLE_SHARED_WORD.md).
Use **single** as a reference. Both modes produce the same guest results
and cycle counts in the matched tests below. The estimate has no silicon
calibration.

## Running a firmware image

Use the usual Xtensa system build with TCG and the classic ESP32 machine.
Keep the project's existing ROM, flash, serial and display options. Select
one of these sets of machine and accelerator arguments.

| Purpose | Arguments |
| --- | --- |
| One vCPU thread, two guest cores | `-M esp32,cycle-timing=on -smp 2 -accel tcg,thread=single` |
| Single-step timing reference, grouping disabled | `-M esp32,cycle-timing=on -smp 2 -accel tcg,thread=single,one-insn-per-tb=on` |
| Two vCPU threads, two guest cores | `-M esp32,cycle-timing=on -smp 2 -accel tcg,thread=multi` |
| Two vCPU threads, cap at 1× | `-M esp32,cycle-timing=on,cycle-realtime=on -smp 2 -accel tcg,thread=multi` |

The same cap works with `thread=single`. The default leaves cycle timing off.
With the option on, select the thread count explicitly for reproducibility.
The mode requires two guest cores and TCG. It rejects icount and replay,
blocks migration and fixes the settings at machine creation. UART pacing
remains independent. This branch uses the baseline UART implementation.

The cap waits when modeled time would pass the host's elapsed running VM
time. Pauses are excluded. The scheduler still processes every event when
the host falls behind. The cap cannot guarantee real-time performance.
For throughput measurements leave `cycle-realtime` off.

QMP `query-cpus-fast` reports the actual thread IDs. With timing enabled,
`qom-get` at path `/machine` exposes the following read-only counters and
the [additional scheduling counters](ESP32_CYCLE_PARALLEL.md#scheduling).

* `cycle-ticks` counts shared CPU clock edges, independent of CCOUNT writes.
* `cycle-ns` is virtual time rounded down to a whole nanosecond.
* `cycle-paired-insns` counts completed pairs of eligible instructions.
  Single executes these grants sequentially. Multi dispatches them to both
  workers. The counter measures eligibility and completion, not host overlap.
* `cycle-solo-grants` counts dispatches to a sole runnable core with a
  multi-cycle budget. `cycle-solo-insns` counts instructions retired in
  those dispatches, including continuations on the APP worker.

## Model and scope

The timing class and integer operand masks are emitted by the Xtensa
translator. Execution helpers run on TB hits as well as first execution.
The model rotates masks by WINDOW_BASE and checks readiness before the
instruction has visible effects. Each core has its own accounting transaction.
One thread at a time advances the common clock. The next runnable issue
or virtual timer determines the next boundary. A waiting core rejoins at
the current time. Equal issue times use a rotating priority. A kick before
entry leaves priority unchanged.

The fixed `lx6-estimate-v1` profile uses the following costs in CPU cycles.

| Class | Issue | Result ready | Additional cost |
| --- | ---: | ---: | --- |
| Integer, system, store | 1 | 1 | |
| Load, multiply | 1 | 2 | Dependent instructions wait for the result |
| Branch, call | 1 | 1 | 2 when the next PC differs from fall-through |
| Barrier, floating point | 2 | 2 | |
| Integer divide, remainder | 8 | 8 | |
| Synchronous fault | 3 | — | Flush outstanding work |

Ordinary load/store and literal-load addresses drive the data cost. A
peripheral access adds two cycles. In the directly mapped DRAM range a
32 KiB bank accepts one access per cycle. A conflicting ordinary access
waits before touching memory. Atomics and other shared actions execute
serially. Atomics do not currently reserve a bank slot. The initial profile
uses flat fetch costs and groups other decoded operations under their
general class. The accounting library includes synthetic cache tests.
Actual flash fills, PSRAM, physical aliases, DMA contention, floating-point
dependencies and individual pipeline penalties still require modeling.
The profile makes no precision claim for the costs of those operations.

Both schedulers bound translated execution and disable block chaining in
this mode. The original build measured below grouped at most 256 straight-line
24-bit ADDI or NOP instructions in each core's private IROM. The
[current scheduler](ESP32_CYCLE_PARALLEL.md#scheduling) also groups other
register operations, selected branches and checked DRAM accesses. MTTCG
keeps CPU affinity and uses a BQL condition wait outside guest execution
to join work. Asynchronous host input is not recorded or replayed.

When only one core can run, both modes use the same bounded TCG path.
The translator marks instructions eligible for local execution. Each
issue checks operand readiness and the earlier of the next virtual timer
and a 384-cycle limit. Memory instructions also check the runtime address.
MMIO, atomics and unclassified effects require individual scheduling.
When PRO sleeps and the coordinator is waiting, the APP worker can handle
up to 64 additional runs per dispatch with the big QEMU lock held between
runs. It rechecks both cores, pending events and frequency before advancing
time. Timer callbacks stay with the coordinator. Real-time pacing disables
this continuation.

Time accumulates in twelfths of a nanosecond at 40, 80, 160 and 240 MHz.
CCOUNT uses clock edges plus the guest's write offset. CCOMPARE uses the
same absolute phase and the existing Xtensa interrupt timer. Other timers
run on the first CPU edge at or after their integer deadline. Both FRC
timers, TIMG counters and pending alarms rebase when the APB rate changes.
APB rebasing preserves whole peripheral ticks and discards sub-tick progress.

## Reproducing the checks

From the source root, use a fresh output directory. The ROM fixtures are
generated locally from LX6 instruction encodings. The controller uses
QTest stdio and an owned QMP connection on loopback. It needs no board,
SDK or external firmware. Use `python3` or the local Python interpreter.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror \
  -I tests/unit/esp32-timing-standalone -I include \
  hw/xtensa/esp32_timing.c tests/unit/test-esp32-timing.c \
  -o test-esp32-timing
./test-esp32-timing
python3 tools/test_esp32_cycles.py --qemu build/qemu-system-xtensa \
  --out .build/cycles-run --samples 7 --loops 8192
python3 tools/test_esp32_clock_stall.py --qemu build/qemu-system-xtensa \
  --rom-dir pc-bios --out .build/clock-regression
```

The unit case is also registered as `test-esp32-timing` in Meson.
The local Windows check compiled the standalone version. The system build
used the existing MinGW Xtensa compile database and unchanged link inputs
from the retained `388818e164` build, with all eleven selected translation
units compiled in a separate directory. This was an incremental build.
The baseline and separate UART executables retained their original hashes.

## LX6 test coverage

The [complete opcode matrix](ESP32_LX6_MATRIX.md) adds one test per
decoder entry on both cores in all three modes. It separates expected
exceptions and known model limitations from ordinary instruction results.

The ESP32 opcode table in `target/xtensa/core-esp32/xtensa-modules.inc.c`
contains 513 named entries, including 197 register-specific RSR, WSR and
XSR variants. The 39 `test_*.S` files in `tests/tcg/xtensa` target the
sim machine with dc232b and icount by default. Their feature guards matter.
For example, dc232b disables `XCHAL_HAVE_FP` and the ESP32 enables it.
Those files were outside this run.

The `timing_classes` ROM in `tools/test_esp32_cycles.py` exercises all ten
classes of the current profile on both LX6 cores. The expected intervals
include the initial RSR.CCOUNT in each row. Both cores returned CCOUNT
samples 12, 21, 28, 36 and 51 in the step reference and both optimized modes.

| Classes exercised | Instructions between samples | Cycles |
| --- | --- | ---: |
| System and barrier | MEMW, ISYNC, RSYNC, DSYNC | 9 |
| Floating point | WFR, ADD.S, RFR, with distinct core inputs | 7 |
| Call, integer and branch | CALLX0, ADDI, RET | 8 |
| Store, load, divide, multiply and integer | S32I, L32I, QUOU, MULL, ADDI | 15 |

Before the subword and atomic extensions, the run with
`--loops 2048 --memory-loops 8192 --samples 2` completed
147 VMs with QMP quit, EOF, zero exit and no controller errors. The
incompatible icount launch was rejected separately. The suite included 19
two-core and 16 solo/wakeup cases compared in all three modes. These cover
all 34 operations in the paired register allowlist, DRAM arbitration,
shared-word ordering, narrow accesses, exception delivery and timer
boundaries. The suite checks representative programs. It does not establish
per-opcode coverage, all operand combinations or silicon timing accuracy.

## Original ADDI and NOP build results

The [machine-readable samples](validation/esp32-cycle-comparison-20261220.json)
identify the tested executable. The implementation through `8a9acb00fb`
and tests through `9ea08b3e44` ran on Windows x64. The final comparison
had 48 successful QMP quits with exit zero, actual stdout EOF and no
controller errors. The negative icount combination was rejected separately.

* All 16 standalone accounting cases passed. The existing clock and stall
  regression passed in stopped QTest and icount. All 274 synthetic IDF
  compatibility MMIO checks passed.
* Both modes passed ordinary TCG smoke, gated APP release, 40 → 160 → 40 MHz,
  CCOUNT wrap and three compare lines at 240 MHz, compare acknowledgment,
  WAITI wake at cycle 4096 and IRQ delivery during paired work at cycle 4096.
* Both observed the same S32C1I winner and same-bank store samples 10 and
  11. LACT read 20, 60 and 84 across the APB changes. FRC1 read 174.
  The LACT alarm fired. A divide, multiply and dependent add sequence
  between CCOUNT reads took 12 cycles before and after system reset.
* Three stop/resume interruptions preserved both results and final counts.
  A paced 4,000,000-cycle wait at 40 MHz took about 108 ms in single
  and 106 ms in multi, excluding a deliberate 60 ms pause.

Each workload ran seven times per mode, alternating which mode went first.
Each sample starts a fresh VM. Host elapsed time covers QMP continue,
guest work, polling at 2 ms, stop and mailbox reads. VM creation and quit
are outside that interval. For these measurements each core ran 8,192
iterations at 40 MHz, uncapped. The guest columns give elapsed CCOUNT
from the two RSR instructions on PRO and APP.

| Work per iteration | Guest cycles PRO / APP | Single median (range), ms | Multi median (range), ms |
| --- | ---: | ---: | ---: |
| 256 register increments plus loop control | 2,129,919 / 2,129,919 | 503.4 (488.2–525.6) | 436.7 (390.4–472.7) |
| Load, increment and store to separate words on one bank plus loop control | 65,535 / 65,536 | 34.4 (33.0–36.3) | 110.5 (107.6–119.0) |

The arithmetic case completed 2,097,152 paired instructions per core and
returned 2,097,152 and 2,097,153 from different starting values. Multi
reduced median host time by 13.3%. Windows thread CPU time medians were
500 ms for the single worker and 391 / 328 ms for the two workers.
The DRAM case completed zero paired instructions. Both words ended at
8,192 and multi took 3.21× the single wall time. Worker CPU medians were
31 ms and 94 / 94 ms respectively. Thread times have coarse resolution.

These are controlled instruction streams. The later
[PowerManga LZ4 check](ESP32_CYCLE_LZ4.md) measures a normal firmware
boot and compares one group with recorded board timings. See the
[design snapshot](ESP32_CYCLE_TIMING_DESIGN.md) for broader goals.
