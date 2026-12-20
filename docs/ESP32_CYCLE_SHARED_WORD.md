# ESP32 shared-word scheduling in cycle mode

Windows x64, 20 December 2026, implementation and tests at `c852133644`.
This extends the [parallel LX6 scheduler](ESP32_CYCLE_PARALLEL.md) on the
classic ESP32. Use the existing [launch options](ESP32_CYCLE_TIMING.md).
The accelerated path needs two guest cores, `cycle-timing=on` and
`-accel tcg,thread=multi`. The default clock, UART and cost profile are
unchanged.

## Results

Both cores ran 65,536 iterations at a modeled 40 MHz with the real-time
cap disabled. The first three numeric columns give median elapsed host
milliseconds. Each row includes seven samples per configuration. Ratios
divide the corresponding baseline median by the current multi median.

| Access pattern | Current single | Previous multi | Current multi | vs single | vs previous multi |
| --- | ---: | ---: | ---: | ---: | ---: |
| Both write, PRO first | 160.197 | 589.462 | 80.106 | 2.00× | 7.36× |
| Both write, APP first | 161.306 | 590.323 | 77.550 | 2.08× | 7.61× |
| APP reads the value just stored by PRO | 222.547 | 835.354 | 114.384 | 1.95× | 7.30× |
| Both read | 138.563 | 721.994 | 134.775 | 1.03× | 5.36× |
| Only PRO writes | 239.749 | 988.644 | 101.617 | 2.36× | 9.73× |
| Only APP writes | 140.659 | 294.616 | 87.060 | 1.62× | 3.38× |

For the first row the median APP worker dispatch count fell from 131,091
to 9,405. The guest still observed 524,287 elapsed cycles on PRO and
524,288 on APP, with accumulators 131,071 and 131,072. Each core loaded
the same initial value before either store. In the staggered case, the
cores observed one another's writes and the final word was 196,608.

Current multi beat current single in all seven comparisons on each row
with a writer. With two readers it won five of seven. The ranges overlap
(124.5–156.1 ms multi and 134.6–160.3 ms single), so that small median
difference is inconclusive. These are synthetic private-IROM workloads.
Host scheduling affects elapsed time. Firmware throughput and the model's
absolute timing error on silicon remain unmeasured.

[Raw comparison](validation/esp32-cycle-word-comparison-20261220.json)
includes both binary hashes, order, host samples, thread CPU times and
dispatch counts. Each triple used a fresh VM for each configuration,
cycling through all six permutations and repeating the first. QMP thread
IDs confirmed one or two vCPU threads. The timer covers continue, guest
execution, polling at 2 ms, stop and mailbox reads. Startup and quit are
excluded. Each guest returned two triples of initial CCOUNT, final CCOUNT
and accumulator. All 126 VMs passed the independent result and memory
checks, agreed across configurations, quit through QMP and closed with EOF,
exit zero and no controller errors.

## How the workers synchronize

The [coordinator](../hw/xtensa/esp32_cycles.c) plans up to 64 modeled cycles
on each core, including a mask of loads and stores and a separate store
mask. A group still needs a stable aligned word in directly mapped DRAM
per core. A simultaneous bank request goes through the rotating arbiter.
A single vCPU thread keeps the previous ordered execution path.

With two workers and multiple changes of ownership, each core uses a
private copy of the peer's schedule. Before a load it checks that the peer
has completed its last earlier store. Before a store it checks the peer's
last earlier load or store. Two reads can overlap. In a read-only group
neither worker needs to publish progress for each access.

The writer of each progress counter publishes the completed slot plus one
with release ordering after TCG retires the instruction. The other worker
uses an acquire load. Publishing at address calculation would expose an
unfinished store. The counters are cleared before dispatch. A worker polls
at most 1,024 times for a dependency. If the peer stops or falls behind,
the worker exits before issuing that instruction. The coordinator merges
the actual prefixes and can retry without adding modeled wait cycles.

The scheduler rounds each loop against the original verified interval.
A private tail after the last access can finish within that interval when
no access from that core was trimmed. This keeps staggered loops aligned
at their respective headers. No group extends beyond the next timer.
MMIO, dynamic addresses, atomics and unsupported code keep the conservative
path. The guest still executes all loads and stores through TCG.

QMP `qom-get` on `/machine` exposes `cycle-interleaved-groups`, the subset
of `cycle-ordered-groups` dispatched together with checked word dependencies.
These groups are excluded from `cycle-memory-pairs` and `cycle-paired-insns`.
The `cycle-handoffs` counter measures worker dispatches, not OS switches.

## Reproduction and controls

Use fresh output directories and a previous executable with the counters
from the [preceding build](ESP32_CYCLE_PARALLEL.md). The
[test driver](../tools/test_esp32_cycles.py) creates all ROMs locally.

```sh
python3 tools/test_esp32_cycles.py --qemu build/qemu-system-xtensa \
  --compare-word previous/qemu-system-xtensa --memory-loops 65536 \
  --samples 7 --out .build/word-comparison
python3 tools/test_esp32_cycles.py --qemu build/qemu-system-xtensa \
  --samples 3 --loops 8192 --memory-loops 65536 --out .build/word-tests
```

The second command passed 106 VMs. It includes 18 programs checked against
a single thread with one instruction per translation block, each repeated
on both schedulers. The tests compare both possible writer orders, seeded
reader cases and dependent reads across loop iterations. At cycles 37, 38
and 39, interrupts observed 8, 9 and 10 in the shared word. This distinguishes
the state before, between and after the fifth pair of stores. Three stop
and resume events during shared-word loops preserved the clock and results.
Incompatible icount was rejected separately. The 16 timing unit cases,
clock and stall regression, 274 synthetic ESP-IDF MMIO checks and eight
VMs in the older two-build comparison also passed.

[Control samples](validation/esp32-cycle-word-controls-20261220.json)
include the three-sample suite and a separate 24-VM comparison of the two
multi-threaded builds. The latter alternated previous and current on the
same `alu`, `mixed`, `dram` and `banks` programs. Changes in median time
ranged from −4.2% to +4.8%. In the separate suite multi took slightly
longer than single for these four controls. The gains above apply to the
specified shared-word programs.

The local MinGW build used a separate output directory with the retained
Xtensa link inputs and eleven recompiled translation units. The final
scheduler edits recompiled `hw/xtensa/esp32_cycles.c` before linking.
The previous executable retained the digest recorded in the earlier report.
