# Parallel LX6 execution in estimated-cycle mode

Classic ESP32, Windows x64, 20 December 2026. This snapshot measured the
first scheduler for independent DRAM words. See the subsequent
[shared-word scheduler and three-way results](ESP32_CYCLE_SHARED_WORD.md)
for the current behavior when both cores touch one word.
The [clock model and launch options](ESP32_CYCLE_TIMING.md) are unchanged.
Cycle timing remains opt-in. Enable it with `-M esp32,cycle-timing=on -smp 2`
and select `-accel tcg,thread=single` or `-accel tcg,thread=multi`.
Both run two guest cores. The measurements leave the real-time cap off.

## Matched guest programs

Each entry shows median host elapsed time over seven fresh VMs per mode.
The order alternated within each pair. Timing covers QMP continue, guest
execution, 2 ms polling, stop and mailbox reads. Startup and quit are
excluded. The guest columns give the difference between two CCOUNT reads
per core at a modeled 40 MHz. Guest outputs and counts matched in every
pair. Speedup is the single-thread median divided by the two-thread median.

| Work per core | Iterations | PRO / APP cycles | Single, ms | Multi, ms | Speedup |
| --- | ---: | ---: | ---: | ---: | ---: |
| 256 register increments and loop control | 8,192 | 2,129,919 / 2,129,919 | 483.435 | 278.508 | 1.74× |
| Mixed 16-bit and 24-bit register operations | 8,192 | 2,039,807 / 2,039,807 | 526.454 | 319.969 | 1.65× |
| Different words in one bank | 65,536 | 524,287 / 524,288 | 104.508 | 75.819 | 1.38× |
| Different banks | 65,536 | 524,287 / 524,287 | 104.285 | 69.925 | 1.49× |
| One shared word | 65,536 | 524,287 / 524,288 | 159.577 | 594.645 | 0.27× |

[Raw paired samples](validation/esp32-cycle-parallel-20261220.json) include
vCPU thread CPU times, counts of APP worker dispatches and observed words.
Each group of three words contains starting CCOUNT, ending CCOUNT and
accumulator. The same-bank case needed 9,382 APP dispatches, including
9,365 groups of independent memory operations. The shared-word case needed
131,091 APP dispatches and 131,071 ordered groups. It took 3.73× as long
with two workers. The two increments in that program differ by design.
Both cores read the old value before the corresponding stores, so the last
store determines the result. The test also checks the opposite order.

### Comparing builds with two workers

A [separate paired run](validation/esp32-cycle-memory-20261220.json)
used identical programs on the original ADDI/NOP build and the current
build, seven samples each, **8,192 iterations** per core. Compare times
within this table only. Both versions returned identical results and counts.

| Work | Previous median, ms | Current median, ms | Speedup |
| --- | ---: | ---: | ---: |
| Different words in one bank | 113.060 | 13.558 | 8.34× |
| One shared word | 107.453 | 54.497 | 1.97× |

These are ROM microbenchmarks. The speedups depend on instruction mix,
contention and host scheduling. Full firmware throughput and silicon timing
accuracy remain unmeasured. The calibration and cache limitations of the
[original profile](ESP32_CYCLE_TIMING.md#model-and-scope) still apply.

## Scheduling

The [coordinator](../hw/xtensa/esp32_cycles.c) uses the Xtensa decoder
to identify 42 eligible instruction forms in private IROM.

* Register operations include `nop`, `nop.n`, `mov.n`, `movi`, `movi.n`,
  `add`, `add.n`, `addi`, `addi.n`, `addmi`, `addx2`, `addx4`, `addx8`,
  `sub`, `subx2`, `subx4`, `subx8`, `abs`, `neg`, `and`, `or`, `xor`,
  `min`, `max`, `minu`, `maxu`, `moveqz`, `movnez`, `movltz`, `movgez`,
  `slli`, `srli`, `srai` and `extui`.
* `beqz`, `bnez`, `bltz` and `bgez` can end a block.
* `l32i`, `l32i.n`, `s32i` and `s32i.n` qualify for checked DRAM groups.

A register group covers up to 384 instructions per core. Four cached runs
per core are checked against PC, LEND, available bytes and current code.
Scans stop at page and hardware loop boundaries. Interrupts, debugging,
window checks and pending work can inhibit grouping. Both scheduling paths
respect the next virtual timer deadline. TCG executes each instruction.

For memory, the coordinator plans up to 64 issue cycles using per-core
bit masks. Each core can touch one stable, directly mapped, aligned word
per group. The plan accounts for load dependencies, including a load from
the preceding group. Repeated blocks require a verified back edge, stable
addresses and a predictable branch condition. The actual PC must return
to the loop header before each repetition. TCG checks actual addresses
against the plan. The coordinator uses actual issue and access masks when
updating bank occupancy and rotating priority.

Different words can run concurrently if the same 32 KiB bank is never
needed by both cores in one issue slot. Collisions return to the ordinary
arbiter. In this build, accesses to one word executed in timestamp order
with at most one change of owner per group. The current multi-threaded
implementation can hand off the word within the group.
Unknown addresses, MMIO, atomics and
other unsupported effects keep the conservative path.

Read the following counters with QMP `qom-get` on `/machine`.

| Property | Meaning |
| --- | --- |
| `cycle-paired-insns` | Smaller retired instruction count from each joint dispatch, accumulated across register and disjoint memory groups |
| `cycle-memory-pairs` | Disjoint groups in which both cores accessed DRAM |
| `cycle-ordered-groups` | Same-word groups in which both cores accessed DRAM, including interleaved groups in newer builds |
| `cycle-handoffs` | Dispatches to the APP worker in multi mode |

The counters describe scheduling decisions. Use `query-cpus-fast` to
confirm the thread assignment. OS context switches and actual overlap
cannot be inferred from these counts.

## Reproduction and checks

Use fresh output directories and compatible Xtensa system executables.
The earlier build is needed only for the second command. The
[test driver](../tools/test_esp32_cycles.py) creates both cores' ROMs locally.

```sh
python3 tools/test_esp32_cycles.py --qemu build/qemu-system-xtensa \
  --out .build/pairs --samples 7 --loops 8192 --memory-loops 65536
python3 tools/test_esp32_cycles.py --qemu build/qemu-system-xtensa \
  --previous-qemu previous/qemu-system-xtensa \
  --out .build/versions --samples 7 --memory-loops 8192
```

The first run covered 20 existing checks, 33 differential runs and 70 timed
runs. The second covered 28 timed runs. All 151 VMs exited with QMP quit,
stdout EOF, exit zero and no controller errors. The incompatible icount
option was rejected separately. After adding the version comparison, a
shorter 63-VM run also passed.

The differential tests compare both modes against
`-accel tcg,thread=single,one-insn-per-tb=on`, which disables grouping.
Eleven programs cover mixed register widths, both bank layouts, both
orders of same-word writes, a changed base register causing an alias,
MMIO, an interrupt inside a loop, and three additional branch conditions.
At cycle 37 each interrupt handler observed register value 5 and memory
value 4. This checks that grouping stops before the fifth store.
All 16 standalone timing tests, the stopped QTest and icount clock/stall
regressions, and 274 synthetic ESP-IDF MMIO checks passed.

The implementation through `cd34d568d7` used an incremental MinGW build
with the retained Xtensa link inputs described in the
[original build notes](ESP32_CYCLE_TIMING.md#reproducing-the-checks).
The comparison driver is at `5520e66c18`. Both JSON files identify the
executables by SHA-256. The previous executable is the one recorded in
the [original measurements](validation/esp32-cycle-comparison-20261220.json).
