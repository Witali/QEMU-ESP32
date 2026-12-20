# ESP32 LX6 DFP hardware probe

Use the classic dual-core ESP32 only. The operator must have exclusive
use of the board after the preceding firmware has been restored. The
probe interrupts the running application, downloads to internal RAM
using the [Espressif ROM protocol](https://docs.espressif.com/projects/esptool/en/latest/esp32/advanced-topics/serial-protocol.html),
then resets the board. It issues no flash or SD commands. A successful
reset check sees normal SPI flash boot and a ROM entry marker. Verify the
application separately if its menu or other services matter.

## Collect

Use Python with esptool 4.x and an Espressif Xtensa toolchain on PATH.
The tested build tools are esptool 4.12 and GCC 14.2. Use a fresh output
directory for every invocation. Omitting `--port` only builds and
disassembles the test image. The standalone protocol tests require no
serial libraries or hardware.

```sh
python -B tools/esp32_lx6_f64/test_probe.py
python -B tools/esp32_lx6_f64/board.py --prefix xtensa-esp32-elf- --group smoke --out .build/dfp-smoke --port COM8
python -B tools/esp32_lx6_f64/board.py --prefix xtensa-esp32-elf- --group basis --out .build/dfp-basis --port COM8
python -B tools/esp32_lx6_f64/board.py --prefix xtensa-esp32-elf- --group check --out .build/dfp-check --port COM8
```

Run serially at the fixed 115200 baud. Stop on any failure and inspect
the reset outcome before another run. A busy-port failure occurs before
any device access. Keep the generated files private. Pass the
`results.json` paths and SHA-256 digests to the emulator developer.

| Group | Inputs | Purpose |
| --- | ---: | --- |
| smoke | 3 | Mixed bits, all zero and all one |
| basis | 810 | Vary operands, individual bits, state, carries, exponents and deterministic random data |
| check | 128 | Separate deterministic random sample for validation |

The image contains 53 instruction forms and a NOP control. GNU objdump
must agree with the mnemonic, operands and replay encoding of every
instruction before the serial port opens. Both cores load the same
initial values for each measurement. The input order is R, S, T,
F64R_LO, F64R_HI, F64S, SAR. Each output row holds the destination
(or the R sentinel for WF64R) and the four final state words. PRO
compares APP results before sending its own. The receiver checks both
core IDs, counts, input CRC, frame CRC, zero differences and every NOP
control. Reports contain synthetic data only. No hardware timing is
inferred from the serial session.

## Replay

The [recorded synthetic registers](../../docs/validation/esp32-lx6-f64-20261220/)
allow regression testing without connecting to a board. The three JSON
files contain only test inputs, forms, numeric outputs, checksums and the
probe image digest. Replay verifies the same CRC after XZ decompression.
The offline tests also verify the SHA-256 of each original JSON file.

```sh
for group in smoke basis check; do
  python -B tools/esp32_lx6_f64/replay.py --qemu build/qemu-system-xtensa \
    --receipt "docs/validation/esp32-lx6-f64-20261220/$group.json.xz" \
    --out ".build/replay-$group" || exit 1
done
```

Control-only and fresh-data examples follow.

```sh
python -B tools/esp32_lx6_f64/replay.py --qemu build/qemu-system-xtensa --out .build/dfp-controls
python -B tools/esp32_lx6_f64/replay.py --qemu build/qemu-system-xtensa --receipt .build/dfp-check/results.json --out .build/dfp-compare
```

Without a receipt the test checks only the control path on both CPUs.
With a receipt it checks the input set, CRC and controls, then replays
the selected instructions in step, single and multi modes. Use
`--only rf64r wf64r` for a subset. APP traverses each batch in reverse
order to expose any state shared accidentally between cores. The two
optimized modes must also match the step cycle samples. Unimplemented
instructions trap and fail the replay. These checks complement the
[opcode matrix](../../docs/ESP32_LX6_MATRIX.md).
