# Classic ESP32 LX6 double-precision assist

The [ESP32 core configuration](../target/xtensa/core-esp32/core-isa.h)
sets `XCHAL_HAVE_DFP_ACCEL=1` and `XCHAL_HAVE_DFP=0`. The eleven assist
instructions manipulate pieces of a double held in integer registers and
per-core state. They do not provide a complete double-precision FPU.
The [Espressif save area](https://github.com/espressif/esp-idf/blob/master/components/xtensa/esp32/include/xtensa/config/tie.h)
identifies F64R_LO, F64R_HI and F64S as user registers 234–236.
The [generated ISA](../target/xtensa/core-esp32/xtensa-modules.inc.c)
specifies operands and state dependencies. The public
[Cadence ISA summary](https://www.cadence.com/content/dam/cadence-www/global/en_US/documents/tools/silicon-solutions/compute-ip/isa-summary.pdf)
reviewed for this work does not specify these accelerator transformations.
The following arithmetic rules are inferences from one dual-core ESP32.

## Measurements and replay

The [RAM probe](../tools/esp32_lx6_f64/README.md) at
`85d8b8a580d4e85c3574e79418211d1a7fe53c22` ran in a separate, exclusive
physical session. All three transfers completed with matching core
outputs, input and frame CRCs, NOP controls and normal SPI boot entry
after reset. The probe issued no flash or SD writes. Each observation
contains the destination (a sentinel for WF64R), both halves of F64R,
F64S and SAR. Only synthetic test data and digests are retained.

| Group | Input rows | Forms per row | Matched PRO/APP pairs | QEMU core observations across three modes |
| --- | ---: | ---: | ---: | ---: |
| Smoke | 3 | 54 | 162 | 972 |
| Basis | 810 | 54 | 43,740 | 262,440 |
| Independent check | 128 | 54 | 6,912 | 41,472 |
| Total | 941 | 54 | 50,814 | 304,884 |

Each row has 53 instruction forms plus one NOP. Some smoke inputs also
occur in the basis. The check group uses another seed and has no overlap
with the basis. The [offline replay](../tools/esp32_lx6_f64/replay.py)
loads fresh state before each operation, reverses the APP traversal in
each batch and compares each of the five words to the hardware result.
It checks that both optimized schedulers reproduce step's final CCOUNT
samples. See the [reproduction commands](../tools/esp32_lx6_f64/README.md#replay).

## Validation on 20 December 2026

The [run summary](validation/esp32-lx6-f64-20261220/summary.json)
binds the synthetic corpus, probe, source, Windows x64 executable, test
controllers and observations by digest. A separate incremental build
compiled the changed units and linked against retained objects. The
baseline executable was preserved. Replaying both the original JSON
and the compressed corpus produced identical reports with zero mismatches.
The counts above include one replay, with 78 fresh VMs. Excluding NOP,
there were 49,873 paired hardware rows and 299,238 QEMU observations.

The [matrix](validation/esp32-lx6-f64-20261220/matrix.csv) passed
1,539 VMs in 189.547 host seconds. A separate check compared the ROMs
across modes, inspected the instruction bytes at the test PC and
verified the register snapshots, CCOUNT and peer exchanges against
3,078 core observations. Only the eleven former unsupported rows
changed. The 120 extension cases passed in all three modes. The four
new dependency chains also passed in ordinary single-thread TCG with
cycle timing off, comparing functional state while excluding CCOUNT.
The [scheduler suite](ESP32_LX6_MATRIX.md#reproduction) passed 157 VMs
including shared-word contention, atomics, interrupts and timers.

## Model

The [translator](../target/xtensa/translate.c) handles the four simple
operations inline. The [helpers](../target/xtensa/dfp_helper.c) implement
the stateful arithmetic with integer operations. Neither uses the corpus
at runtime.

| Operation | Observed rule |
| --- | --- |
| RF64R, WF64R | Read low or high half. Write S to high and either T or zero to low. |
| F64SIG | Extract the high 20 fraction bits and set bit 20 for a nonzero exponent. |
| F64SEXP | Replace bits 31–20 of S with the low 12 bits of T. |
| F64CMPL | Write six unsigned low-word tests to the destination and F64S. |
| F64CMPH | Combine high words with low-word flags, clear F64R and update SAR. Selectors 5–10 return signed floating predicates. Selector 11 returns classification and preserves F64S. |
| F64NORM | Count leading zeros of the low 53 bits, optionally limit by the biased exponent, and set SAR. Selector 1 returns the count and preserves F64S. |
| F64ADDC, F64SUBC | Add S or its complement to T or zero. Select F64S bit 18 or 19 as a carry chain. The first selector also controls carry initialization. |
| F64ITER | Optionally shift F64R, perform a conditional trial subtraction, and rotate F64S or shift in a decision bit. Some forms also update the integer destination. |
| F64RND | Pack a signed result into F64R and return its high word. Selectors choose alignment and rounding using the discarded bits and F64R remainder. F64S can force NaN, zero or infinity. |

F64CMPH and F64NORM invalidate cached shift information in the translator.
The [extension tests](../tools/test_esp32_lx6_extensions.py) exercise
immediate shift consumers, chained carries and low-to-high comparisons.
The full instruction matrix also exchanges results through shared memory.

## Limits

This is a functional model of the measured forms. Random sampling cannot
establish every transition. In particular the F64CMPH extreme exponent
cutoffs (sum below 960 and difference-derived exponent below −53),
simultaneous exceptional flags, F64ITER high-bit combinations and F64RND
underflow during left normalization need more directed hardware probes.
The probe checks individual instructions with explicit inputs. The chained
programs are emulator regressions. No hardware instruction latencies,
compiler use, complete IEEE arithmetic routines or other chips were
validated by this experiment. The cycle scheduler's costs are unchanged.
