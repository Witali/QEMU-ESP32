# ESP32 time from estimated cycles with one or two host threads

See [the experimental implementation](ESP32_CYCLE_TIMING.md) and
[parallel scheduling tests and measurements](ESP32_CYCLE_PARALLEL.md)
for the subset implemented after this design snapshot. The wider cache,
ordering and calibration requirements below remain design goals.

Design only, 20 December 2026. **Give each ESP32 core its own host thread
when parallel execution is selected.** Retain a single-threaded reference
that produces the same modeled events. Choose 1× playback or maximum
throughput independently of the number of workers. Leave the existing
fast TCG path and UART pacing policy independent of these choices.

## What works today

The retained Windows Xtensa build targets a 32-bit guest on a 64-bit host
and enables `TARGET_SUPPORTS_MTTCG`. Its ordinary two-core PowerManga launch
used `-smp 2` with no icount or threading override. By configuration that
selects one host thread per core. Host scheduling determines concurrent
execution. The launch report did not capture live thread IDs.

| Guest time source | Execution | Status |
| --- | --- | --- |
| Running VM host clock | One thread per core, `-accel tcg,thread=multi` | Existing default for this launch |
| Running VM host clock | Both cores share `ALL CPUs/TCG`, `-accel tcg,thread=single` | Existing |
| Uniform instruction counting | One shared thread, `-icount` | Existing |
| Estimated cycles | One worker schedules both cores | Proposed reference |
| Same estimated cycles | Two persistent workers, one per core | Proposed acceleration |

See the [Xtensa timing audit](ESP32_XTENSA_TIMING_AUDIT.md),
[fixed work measurements](FIXED_WORK_CLOCK.md) and
[integration log](ESP32_INTEGRATION_PLAN_20261215.md). The timing and
thread paths reviewed here match the retained source at
`388818e1649a8edc1c2ca05c5a62d5d4241e2f28`. The separate generic TCG
invalidation experiment remains outside this design.

## One timeline

At 240 MHz, 240 cycles take 1 µs. Two independent 240-cycle streams starting
together should complete in 1 µs. A shared bank conflict can extend this
interval. An interrupt due at 0.5 µs must be visible before either stream
completes. These are synthetic expectations. Physical costs remain unknown.

Keep a single arbiter for time, resource grants, interrupt ordering and device
events. Each core has its own next issue time, operand and unit readiness,
pending operation and completion time. Advance to the earliest eligible
CPU, resource or timer event. At equal times finish previously granted
operations, service device callbacks in queue order, sample interrupts,
then use a rotating tie break between eligible cores. Recheck zero-delay
work before advancing. A waking core rejoins at the current time.

Model actual fetches even on translated block hits, dynamic branch direction,
register windows, memory aliases, cache state and bank occupancy. Order bank
grants by **arrival time**. A miss known at cycle 0 that reaches the bank at
cycle 10 must leave room for an independent request at cycle 2 that finishes
at cycle 5. A cache fill becomes available on completion. Invalidate stale
reservations when mappings change. Stop with a coverage diagnostic on
unsupported operations or missing costs.

## Safe parallel execution

1. Bound the next interval by the earliest timer, timestamped input, resource
   completion or possible externally visible action on either core. Stop
   before the endpoint. Use the reference scheduler whenever a safe interval
   cannot be proved.
2. Initially run straight-line, non-faulting register work in stable code
   with known local fetch costs. Keep progress private until both workers
   reach the boundary. Cap batch length for control responsiveness. Require
   a shorter grant or a local checkpoint if a worker could exit early and
   affect its peer.
3. Stop before uncertain memory accesses, MMIO, atomics, IRQ or clock changes,
   cache misses, code invalidation, WAITI, runstall or reset. Order and perform
   each visible action exactly once. Never replay an MMIO read or store after
   a wait. Service a sleeping core's peer without waiting for an idle worker.
4. Widen the policy only after checking physical ranges, aliases, DMA, bank
   contention and executable mappings. Ordinary IRAM and DRAM are shared in
   `hw/xtensa/esp32.c:308–314`. A task stack cannot be assumed private.

For example, core 0 has local work through cycle 96, core 1 might issue a
shared write at 60, and an IRQ is due at 40. Both may execute in parallel
before cycle 40. Process the IRQ and recalculate both grants there. The
first host thread to finish has no authority to publish cycle 96.

## Implementation boundaries

* Apply a frozen test profile before accelerator initialization.
  `system/vl.c:3678–3696` applies machine options first.
  `accel/tcg/tcg-all.c:99–119` copies threading state.
  `hw/core/machine.c:1629` installs accelerator interfaces just before board
  initialization. Selecting a different runner inside the ESP32 board init
  would be too late. Reject incompatible profiles, icount, replay, migration
  and uncoordinated MTTCG for the prototype.
* Preserve `accel/tcg/tcg-accel-ops-mttcg.c:55–145` thread registration,
  TLS, RCU, kicks and stop handling. Keep `CF_PARALLEL` on concurrently
  executable translations. Leave `cpu_exec_start/end` sections before
  parking at a barrier. Never hold the big QEMU lock while waiting for a
  peer that may need it. Test exclusive operations in `cpu-common.c:192–318`.
* First add a bounded normal step in `accel/tcg/cpu-exec.c:952–1065`.
  One instruction per translated block still lets the execution loop repeat.
  Disable chaining for this path. Preserve exception handling and longjmp
  cleanup. Track actual entry, retirement including self-branches, both WAITI
  exits, pre-entry interruption and faults before or after data access.
* Publish modeled time through accelerator clock callbacks. Include the
  host deadline and idle wake paths in `util/qemu-timer.c:136,413,600–670`
  and `system/cpu-timers.c:239`. Service virtual timers outside translated
  code with the appropriate lock. Coordinate due AioContext work before the
  next step. When both CPUs sleep, leap to the next device event or wait
  for an external wake if none is pending. Pause freezes guest time.
* For 1× playback, anchor guest time to monotonic host time on resume.
  Wait interruptibly outside locks when ahead. When behind, report lag and
  process every due guest event. Keep guest clocks unchanged. Timestamp
  external inputs for comparisons. Measure uncapped throughput separately.

## Clock checks that must precede performance claims

Carry fractional time across frequency changes. A twelfth of a nanosecond
represents the 40, 80, 160 and 240 MHz periods as 300, 150, 75 and 50 units.
Derive CCOUNT and CCOMPARE from elapsed time, including idle time, with a
shared phase. For elapsed twelfths multiply by MHz, add the previous phase,
divide by 12,000 and carry the remainder. Use checked arithmetic. Preserve
counter writes, wrap, pending interrupts and the full-wrap equality rule.

* At 240 MHz from phase zero, one tick takes 4⅙ ns. The conversions in
  `include/hw/clock.h:275–334` can truncate the deadline to 4 ns while the
  counter still reads zero. Test the exact edge in the arbiter, or round
  the absolute integer timer deadline up and bound dispatch lateness below
  1 ns. Keep one IRQ owner. See `target/xtensa/op_helper.c:39–103` and
  `hw/xtensa/pic_cpu.c:85–114`.
* Test a live LACT counter with divider 2 for 1 µs at 40 MHz APB followed
  by 1 µs at 80 MHz. Expect 20 then 60 ticks. Retroactive conversion would
  give 80. The TIMG and FRC frequency setters assign new rates directly.
  Probe elapsed-count rebasing, watchdogs and pending alarms in both
  directions. Distinguish CPU multiplier changes at fixed APB. This is a
  source prediction awaiting measurement.

## Acceptance sequence

Reuse the existing PowerManga accounting draft and its 21-input, 16-case
host plan. Its single pending transaction needs separate per-core preflight,
reservation and commit before SMP execution. Its calibration profile remains
unbound. At this review the host plan had not run.

1. Verify the accounting cases first. Then check the clock and interrupt
   probes with the reference scheduler and retain all fast-mode regressions.
2. Require identical ordered events, per-core outcomes, timer samples,
   interrupt edges, memory checksums and modeled elapsed time with two
   workers. Perturb host scheduling. Include contention, grant endpoints,
   halted peers, atomics, pause, reset and bounded shutdown.
3. Verify separate worker IDs with QMP `query-cpus-fast`. Compare elapsed
   host time, per-thread CPU time, barrier wait, fallback share, guest seconds
   per host second and 1× lag on matched work. A second worker can cost more
   than it saves.
4. Calibrate against independent board measurements. Hold out kernels and
   complete application workloads. Report errors and coverage separately.
   No physical cycle accuracy or parallel speedup has been established.
