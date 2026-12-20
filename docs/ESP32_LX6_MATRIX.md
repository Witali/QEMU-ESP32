# Classic ESP32 LX6 instruction matrix

The [current matrix](validation/esp32-lx6-f64-20261220/matrix.csv) has one row
for every named opcode in the ESP32 core table at
`target/xtensa/core-esp32/xtensa-modules.inc.c`. This includes 197 RSR,
WSR and XSR register variants. It covers this project's LX6 configuration.
A row represents a specific test vector. Coverage of the decoder table
does not imply all operand values, privilege levels, interleavings or
physical instruction latencies have been tested.

## What a row checks

The [controller](../tools/test_esp32_lx6.py) builds two separate synthetic
ROMs. Both CPUs execute the selected bytes at `0x40000500`. GNU Xtensa
objdump independently checked the instruction boundaries, bytes and
mnemonics of the stimuli. Each case boots a fresh VM in each of the
following modes with `-machine esp32,cycle-timing=on -smp 2`.

| CSV column | TCG options | Reference check |
| --- | --- | --- |
| step | `thread=single,one-insn-per-tb=on` | One vCPU thread, no grouping |
| single | `thread=single` | Optimized one-thread scheduler |
| multi | `thread=multi` | Two distinct vCPU threads |

The controller checks the guest thread mapping through QMP and checks
that the step reference has zero group counters. It checks the expected
result on both guest cores and compares the complete observations in
both optimized modes against step. For the 28 conditional branches PRO
takes the branch and APP falls through. Expected synchronous exceptions
must arrive at the right vector with the correct saved PC and cause.
WAITI uses a timer wakeup at cycle 512.

Each core stores its observations in shared DRAM, executes MEMW and
publishes a distinct marker using S32RI. It waits for its peer with L32AI
before reading the peer's output. The output words initially contain a
poison value. Both peer markers and both observed payloads must match.
This protocol runs even after an expected exception. It checks visibility
and progress under the model's scheduling rules.

The CSV shows the bytes in memory order and the common observations after
the three runs agree. `result` and `aux` are hexadecimal register snapshots
or the trapped PC and cause. `before`, `after` and `sync` are decimal CCOUNT
samples around the test and after the peer read. These include fixture
instructions, control flow and possible counter writes. Their differences
are unsuitable as a table of individual instruction latencies.

## Current coverage

The [DFP hardware comparison](ESP32_LX6_F64.md) covers the eleven
accelerator opcodes previously marked unsupported. Each `hardware` row
uses the first measured vector with selector zero. The separate replay
checks all 53 forms. The other 502 rows match the
[previous matrix](validation/esp32-lx6-extensions-20261220.csv).
The [extension checks](ESP32_LX6_EXTENSIONS.md) describe the
`ocd-only` tests requiring a debugger and the `model` tests for
model-specific intermediate results. All 513 rows passed in all three
modes including the peer exchanges. Some rows intentionally expect
exceptions or test disabled features.

## Original coverage before the extension work

The table below describes the [original matrix](validation/esp32-lx6-matrix-20261220.csv).

| Check | Entries | Meaning of a successful check |
| --- | ---: | --- |
| value | 446 | Selected register, control-flow, memory or timer result matched |
| counter | 3 | Read, write and exchange of CCOUNT matched the expected edge |
| region | 10 | Region-protection behavior, including readback of changed attributes |
| ordering | 10 | No unexpected visible effect and successful exchange, with semihosting off |
| exception | 8 | Expected illegal, syscall or debug exception |
| disabled | 4 | LITBASE variants and WSR.MMID raised illegal instruction in this configuration |
| unsupported | 17 | Missing or explicitly rejected translation raised illegal instruction |
| stub | 13 | Simplified result or unchanged destination in the original implementation |
| unmapped | 2 | RER and WER accessed an unpopulated external register address |

In particular, the 17 unsupported entries include RECIP0.S, RSQRT0.S,
the two DDR transfers, RFDO, RFDD and eleven double-precision accelerator
operations. Thirteen stub cases cover six floating-point steps, six
F64 user-register accesses and READ_IMPWIRE. Some floating-point sequences
use a simplified translation, including a final division or square root.
Passing a regression for these behaviors is not a hardware conformance
claim. The two external register probes do not test a connected device.

## Reproduction

Use an Xtensa system executable with [cycle timing](ESP32_CYCLE_TIMING.md)
and fresh output directories. No board, SDK application or original ESP32
ROM is required. The optional independent disassembler must target ESP32.
The default controller runs the entire table. Use `--only` followed by
mnemonics to diagnose a subset. A per-VM watchdog bounds a stuck guest.
There is no five-minute cutoff on the suite.

```sh
python3 tools/test_esp32_lx6.py --qemu build/qemu-system-xtensa \
  --objdump /path/to/xtensa-esp32-elf-objdump --out .build/lx6
python3 tools/test_esp32_cycles.py --qemu build/qemu-system-xtensa \
  --out .build/lx6-sync --loops 2048 --memory-loops 8192 --samples 2
```

The first command writes a CSV, per-mode observations in `results.jsonl`
and a hashed summary. To reuse a disassembly on a host where the cross
tools run separately, pass `--disassembly` with the output of
`xtensa-esp32-elf-objdump -D -z -b binary -m xtensa stimuli.bin`.
The controller rechecks the full stream against that listing.

## Original run on 20 December 2026

Windows x64, cycle model at `5d751c9e13`, GNU Xtensa objdump 2.43.1 and
a separate listing verified against the exact generated instruction stream.
The [run summary](validation/esp32-lx6-matrix-20261220.json) binds the model
executable, table, test program, CSV and local detailed observations by
SHA-256. The test executed 513 × 3 fresh VMs in 201.046 seconds. All 3,078
core observations matched their expectations, including the classified
limitations above. The two optimized modes matched step on every captured
field. An independent pass compared all ROM pairs across modes, checked
the bytes at the test PC and recomputed the exchange and matrix checks
from the local samples. Negative checks rejected altered mnemonics,
altered bytes, a truncated disassembly and 30 injected observation errors.

The [scheduler regressions](../tools/test_esp32_cycles.py) completed another
157 VMs, including 39 cases in all three modes. They cover atomic winners,
overlapping subword stores, dynamic aliasing, shared-word interleaving,
interrupts on either side of a store and timer wakeups around grouping
boundaries. Every successful VM quit via QMP with exit zero, EOF and no
controller errors. The incompatible icount configuration was separately
rejected as expected.

| Competing stores into 0x12345678 | Both cores read | PRO / APP CCOUNT after reads |
| --- | --- | --- |
| PRO writes low halfword 0x8123 then APP writes byte 1 with 0xc5 | 0x1234c523 | 21 / 19 |
| APP writes byte 1 then PRO writes the low halfword | 0x12348123 | 19 / 21 |
| PRO writes the low halfword then APP writes byte 2 | 0x12c58123 | 21 / 19 |

All three modes also returned the same S32C1I winner. PRO read zero
and stored its marker. APP read the winning marker, which stayed in DRAM.
The following two conflicting stores completed with samples 10 and 11.
These are model consistency checks. No physical device was used.
