# ESP32 LX6 extension coverage

The [intermediate matrix](validation/esp32-lx6-extensions-20261220.csv)
covered 19 of the 30 previously missing or stubbed entries.
Eleven DFP acceleration instructions still trapped at this checkpoint.
The [subsequent hardware comparison](ESP32_LX6_F64.md) covers those
eleven instructions in the [current matrix](ESP32_LX6_MATRIX.md).
The [additional
cases](validation/esp32-lx6-cases-20261220.csv) exercise inputs, state
transitions and numerical sequences beyond one vector per opcode.

## Validation on 20 December 2026

The [run summary](validation/esp32-lx6-extensions-20261220.json) binds
source `124d238d55`, the Windows x64 executable, the controllers and the
two CSV files. The incremental build recompiled the modified target and
cycle model units and linked a separate executable. The retained binary
was unchanged.

| Test | VM runs | Result |
| --- | ---: | --- |
| 513 decoder rows in step, single and multi | 1,539 | All 3,078 core observations matched |
| 116 additional programs in the same three modes | 348 | All results, flags, counters and peer observations matched |
| Scheduler suite including 39 three-mode cases | 157 | Passed, including shared-word ordering, atomics, interrupts and timers |

The opcode sweep took 191.328 seconds and overlapped some additional
tests. Its duration is unsuitable for a speed comparison. Each VM passed
the QMP quit, zero exit, EOF and controller error checks. The scheduler
suite separately rejected incompatible icount options. An independent
check compared the ROMs across modes, the recorded stimulus bytes, the
shared-memory exchange and the output digests. The same Xtensa objdump
listing as the original sweep matched all 513 instruction encodings.

The 13 former stubs and six former unsupported rows changed category.
Three related operations changed as well. MKDADJ.S and MKSADJ.S now
return adjustment fields, and ADDEXPM.S applies its operand's embedded
exponent. The other 491 rows stayed identical to the previous matrix.

## Register and debug behavior

* RUR and WUR access three independent 32-bit registers per CPU.
  [Espressif's ESP32 save area definition](https://github.com/espressif/esp-idf/blob/master/components/xtensa/esp32/include/xtensa/config/tie.h)
  assigns F64R_LO, F64R_HI and F64S to user registers 234 through 236.
* READ_IMPWIRE samples the core's 32-bit input interface defined in the
  [generated ESP32 ISA](../target/xtensa/core-esp32/xtensa-modules.inc.c).
  The model exposes individual bits on the CPU's QDev input named
  `impwire`. Undriven bits start low. No physical GPIO routing is assumed.
* The [Cadence Xtensa ISA](https://www.cadence.com/content/dam/cadence-www/global/en_US/documents/tools/silicon-solutions/compute-ip/isa-summary.pdf#page=467)
  requires an illegal instruction outside on-chip debug mode for LDDR32.P,
  SDDR32.P, RFDO and RFDD. See sections 8.3.143, 8.3.255, 8.3.257 and
  the SDDR32.P entry. Those are the four `ocd-only` rows in the matrix.
  The external `ocd-mode` QDev input arms a single core in a stopped VM.
  The helpers check permission at execution time before memory access.
  The two DDR instructions transfer a word and advance the address by four.
  RFDO with immediate zero resumes at EPC6 with EPS6 restored. RFDD
  dispatches to the relocated debug vector. Both clear the mode.
  [Espressif OpenOCD](https://github.com/espressif/openocd-esp32/blob/master/src/target/xtensa/xtensa.c#L86-L93)
  describes these operations. This interface models the instruction side
  only. Physical JTAG transport, debug entry sequencing, other RFDO
  immediates and the complete Xtensa Debug Guide are outside the checks.

## Single-precision arithmetic

The [Cadence divide and square root sequences](https://www.cadence.com/content/dam/cadence-www/global/en_US/documents/tools/silicon-solutions/compute-ip/isa-summary.pdf#page=110)
use independent instructions. Guest software can observe intermediate
register values and can be interrupted between instructions.

* NEXP01.S normalizes subnormals, retains exponent parity, reverses the
  sign and handles zero, infinity and NaN separately. ADDEXP.S and
  ADDEXPM.S combine signs and exponents while preserving the fraction.
* MADDN.S uses a fused round-to-nearest-even operation with a private
  status copy. DIVN.S applies the exponent adjustment and rounds at
  guest precision under FCR, updating only overflow, underflow and inexact.
* DIV0.S and SQRT0.S use reduced inputs with no flag changes. RECIP0.S and
  RSQRT0.S use the original inputs and update flags. The four estimates
  use SoftFloat and ten significant bits for normal results where rounding
  stays finite. The published manual gives accuracy goals but omits
  lookup table contents.
* MKDADJ.S and MKSADJ.S generate adjustments for later consumption. The
  manual specifies the two fields and data flow, but the reviewed text
  lacks the exact correction codes. This implementation packs a signed
  scale in two five-bit portions carried by the exponent fields and uses
  reserved codes for zero, infinity and a canonical quiet NaN. It does
  not guarantee silicon NaN payloads or the bit pattern of an intermediate
  adjustment. The four estimates and two adjustment generators are
  marked `model`. DIVN.S depends on this convention.

The [extra test driver](../tools/test_esp32_lx6_extensions.py) encodes the
actual instruction bodies of [divs_seq](../tests/tcg/xtensa/test_fp0_div.S)
and [sqrt_seq](../tests/tcg/xtensa/test_fp0_sqrt.S). It checks the raw
binary32 result and FSR for 20 inputs under all four rounding directions.
The suite also covers sticky flags, fused cancellation, coprocessor
disable traps, per-core register isolation, both DDR directions, mixed
debug permission and both return paths followed by a forbidden access.
All cases include a two-core producer and consumer exchange. The CSV
shows the common observations after equality across modes. The auxiliary
register holds FSR for numerical programs and the cause for traps.

## DFP acceleration before the hardware probe

The ESP32 [configuration](../target/xtensa/core-esp32/core-isa.h) enables
DFP acceleration separately from a full double-precision FPU. The generated
ISA supplies operands and state dependencies. The public documentation
reviewed here does not specify the following transformations.

| Instructions | Missing details |
| --- | --- |
| F64ITER, F64RND | Operation selectors, rounding and F64R/F64S transitions |
| F64ADDC, F64SUBC | Carry and borrow control, selector fields and F64S updates |
| F64SIG, F64SEXP | Extraction and exceptional operand rules |
| F64CMPL, F64CMPH | Result encoding and side effects on F64S, F64R and SAR |
| F64NORM | Normalization control, SAR and F64S updates |
| RF64R, WF64R | Selector semantics and mapping of register halves |

The eleven `unsupported` tests in this intermediate run verified an
illegal-instruction trap at the expected PC. No hardware measurements
were made in that run. The current implementation uses separately
collected input and output traces including F64R, F64S and SAR.

## Reproduction

Run the [matrix and scheduler commands](ESP32_LX6_MATRIX.md#reproduction)
and the following additional suite with the same system executable.

```sh
python3 tools/test_esp32_lx6_extensions.py --qemu build/qemu-system-xtensa \
  --out .build/lx6-extra
```
