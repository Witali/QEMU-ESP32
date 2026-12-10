# Frozen ESP32 Xtensa timing audit

Source/documentation review completed on 10 December 2026. No compiler,
benchmark, emulator, board access, model/SDK edit, or runtime calibration was
performed. This report preserves the completed review; it does not implement
a timing mode or resume the unrelated RAW output work.

The executable SHA256 is
`b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf`.
Retained build provenance binds it to model source
`204c719d65cdc8892dcbd2143a9d217d89a6c104`. The actual executable was rehashed
during the review. Source was read from that exact Git revision. Relevant files
in the clean `hybrid-menu-audio` checkout were also verified unchanged from it.
The [receipt](validation/esp32-xtensa-timing-audit-20261210.json) pins source
blobs and the provenance receipt. To inspect a historical source independently
of the current checkout, use `git show 204c719d65cdc8892dcbd2143a9d217d89a6c104:<path>`.

## What the frozen implementation measures

| Source at revision 204c719 | Finding |
| --- | --- |
| `accel/tcg/translator.c:87-96,150-169,218` | The translation loop counts guest instructions and budgets their number. It does not budget physical opcode latency. |
| `accel/tcg/icount-common.c:82-88,121-125,155-157` | Each vCPU contributes executed instructions to a shared count. Virtual time is a bias plus the count shifted by the configured value. Fixed shift 3 means 8 virtual ns per counted instruction. |
| `accel/tcg/icount-common.c:344-385` | Idle clock warping is separate from executed instructions; sleep settings change pacing, not instruction-specific hardware costs. |
| `target/xtensa/op_helper.c:39-46,60-71` | `CCOUNT` is a base plus `clock_ns_to_ticks(cpu->clock, now-time_base)`, using `QEMU_CLOCK_VIRTUAL`. `CCOMPARE` deadlines use the same timeline. |
| `hw/xtensa/esp32.c:228-249` | SoC clock selections update both CPU clock objects. Setting a clock frequency does not model pipeline stalls or instruction throughput. |
| `accel/tcg/tcg-accel-ops.c:199-215`, `system/cpus.c:226-229`, `system/cpu-timers.c:73-82` | Without icount, the ordinary TCG virtual clock follows monotonic elapsed running-VM host time. Instructions completed in that time depend on host execution and scheduling. |

At a nominal 240 MHz, 8 ns corresponds to approximately 1.92 `CCOUNT` ticks
per globally counted instruction, before idle/time-bias effects. That arithmetic
is not measured per-core LX6 CPI. A two-core global instruction total is not
two independent physical core timelines.

There are two different meanings of **ICOUNT**. The architectural Xtensa debug
register and `ICOUNTLEVEL` set `XTENSA_TBFLAG_ICOUNT` in `target/xtensa/cpu.h:780-781`;
`target/xtensa/translate.c:1112,1153-1168` implements that debug mechanism.
Its `dc->icount` is distinct from QEMU's `-icount` and `CF_USE_ICOUNT` budgeting.
Changing the debug mechanism would not create a CPU timing model.

The actual frozen core header, `target/xtensa/core-esp32/core-isa.h:162-178`,
records one load/store unit, four write-buffer entries,
`XCHAL_DATA_PIPE_DELAY=2` (explicitly annotated as the 7-stage configuration),
and core ID `esp32_v3_49_prod`. These are useful configuration constraints,
not a complete timing implementation or independent silicon measurement.

## Public source limits

The official [QEMU icount documentation](https://www.qemu.org/docs/master/devel/tcg-icount.html)
explicitly distinguishes instruction counting from cycle accuracy. The same
warning is already present at `docs/devel/tcg-icount.rst:10-15` in the frozen
revision. No physical per-opcode cost accounting was found in the audited
translator/budget path; this is not evidence of an emulator correctness defect.

[Espressif's Xtensa reference](https://github.com/espressif/xtensa-isa-doc)
describes ISA/ABI/encodings and disclaims being Cadence's official reference.
The [ESP-IDF instruction cycle tables](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/ulp_instruction_set.html)
are for the separate ULP FSM coprocessor. The bounded review of those sources
and [ESP32 TRM v5.9](https://documentation.espressif.com/esp32_technical_reference_manual_en.pdf)
did not find a complete public ESP32 LX6 latency/throughput table. This is a
search finding, not a claim that no configuration-specific manual exists.

[Espressif's public GCC machine description](https://github.com/espressif/gcc/blob/master/gcc/config/xtensa/xtensa.md)
has scheduler reservations at lines 129-182: generic 1, load/RSR/MUL16/MUL32/
FCONV 2, FMADD 4 and store 1, with separate PSRAM-fix constraints. Its generic
comment describes a 5-stage pipeline. This mutable public branch was not bound
to the installed compiler version. Reservations are compiler scheduling inputs;
they are not a complete silicon oracle and cannot simply be summed as runtime
costs. In particular, result latency, issue throughput and dependent stalls
must be distinguished.

Cadence's [memory subsystem whitepaper, page 6](https://www.cadence.com/content/dam/cadence-www/global/en_US/documents/tools/silicon-solutions/compute-ip/tip-optimizesoc-performance-wp.pdf)
distinguishes local-memory latency for 5/7-stage configurations and bus-dependent
delays. Its [toolkit datasheet](https://www.cadence.com/content/dam/cadence-www/global/en_US/documents/tools/silicon-solutions/compute-ip/sw-dev-wp.pdf)
describes a configuration-specific pipeline/cycle-accurate ISS. Neither source
establishes access to the actual ESP32 simulation model or its full timing data.

## Inputs required before an optional calibrated mode

Independent inputs must include exact core/revision and clocks; instruction
result latency versus throughput; dependency, branch and window penalties;
IRAM/DRAM/Flash/cache/MMIO behavior; and dual-core/DMA bus contention.
Physical measurements need pinned per-core `CCOUNT`, measured read overhead,
fixed clocks, dependent chains versus independent streams, hot/cold/aligned
memory cases, and held-out kernels. Espressif's
[measurement guidance](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-guides/performance/speed.html)
requires core pinning for cycle measurements and warns about cache/layout
effects. The board was disconnected, so no physical calibration is claimed.

A future explicitly selectable timing estimate must preserve coherent
`CCOUNT`/`CCOMPARE`, RTOS and peripheral deadlines, and account for parallel
cores rather than interpreting their summed instruction counts as elapsed
hardware cycles. Arbitrary helper sleeps or costs fitted to desired FPS are
not calibration. Existing default behavior and all exact data/event oracles
must remain independent controls. No implementation is proposed as qualified.

The earlier [candidate/baseline functional pair](ESP32_SPI_CUR_CS_PALETTE_DIAGNOSIS.md)
and its receipt remain unchanged at commit
`1c4e0a56ac10b59d12ab8d207792989ea12d079e`: both 40/40 passes are bounded
non-reproduction, no fault snapshot was obtained, the original `cur_cs` failure
remains open, and the announced late host-load overlap prevents a performance
comparison. This timing audit changes none of those conclusions.
