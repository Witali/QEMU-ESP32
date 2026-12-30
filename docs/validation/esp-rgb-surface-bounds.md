# ESP RGB surface bounds

## Compatibility contract

The implementation change is confined to `hw/display/esp_rgb.c`. ESP32 and
ESP32-S3 keep their existing RGB device mappings and console selection. ESP32-C3
does not instantiate this device. No shared console, clock, interrupt, DMA, SoC
initialization, register definitions or installed runtime files are changed.

Supported 16/32-bit formats, 32-bit register accesses, window clamping, packed
source rows, VRAM-offset/internal-RAM sources and update-flag consumption remain
unchanged for valid requests. Unsupported pixel formats are rejected before
changing device state. RGB565 rows are aligned to pixman's four-byte stride;
drawing uses the surface's actual stride, so odd widths keep their pixel layout.

Reset retains the previous pixel-format and content-address register behavior,
restores the existing default window/rectangle registers and discards pending
drawing. It now schedules the matching default-size surface. Invalidation clears
only the currently allocated surface, including when a resize/reset is pending.
All input checks and required calls use ordinary always-on code.

## Regression coverage

`tests/unit/test-esp-rgb.c` includes the production callbacks with real pixman
images and substitutes checked host-copy/clear operations. The shims reject a
bad destination before a write; the test does not run a guest or attempt memory
corruption. It covers:

- Pixel layout and padding for both formats, even/odd widths, packed VRAM and
  internal-RAM source rows, and the last pixel/source boundary.
- Rejected pixel formats and rectangles, invalid source ranges and update-flag
  consumption, including rejection before source/DMA access.
- Format changes, dimension clamping, access width, disabled consoles,
  invalidation, pending resize and reset with both formats.

The unit is registered with Meson when pixman and linker section collection are
available. The standalone runner also compiles and runs it at `-O0` and `-O2`:

```text
python -B tools/test_esp_rgb.py --build <configured-build> --cc <compiler> --output <fresh-output>
```

Add `--qemu <fresh-xtensa-executable> --rom-dir pc-bios` to check normal RGB565
and XRGB8888 rendering through real ESP32/S3 MMIO, QMP screenshots and system
reset. This integration check uses supported settings only, CPU-stopped QTest,
synthetic white pixels and loopback control sockets.

In this checkout, `ui/ui-qmp-cmds.c:ppm_save` writes pixman's padded RGB24 row
stride to its PPM output. The odd-width integration fixture checks visible
pixels row by row and excludes that padding; shared screenshot code is unchanged.

Build the configured QEMU targets first so their generated headers exist. The
runner reuses compilation flags, records source/product hashes and exits on any
failed build or check. QEMU does not support `NDEBUG`; the test checks themselves
do not use assertions. Its unwind/section flags affect only the native harness.

Chip compatibility is checked using separately built executables and existing
firmware-free ESP32 clock/reset and SPI-panel tests, ESP32-C3 ISA/IRQ/reset tests,
and the ESP32-S3 dual-core mapping test. Build and test outputs belong in a fresh
ignored `.build/` directory. Do not install or activate the test binaries as part
of this validation.

## Validation on 2026-12-30

All checks passed against isolated Windows builds under
`.build/rgb-surface-fix-20261230/`, using the existing GCC 16.1.0 toolchain:

- Xtensa and RISC-V system targets built with warnings treated as errors.
- Meson's `test-esp-rgb` passed. The standalone callback test passed 4,430
  always-on checks per run at both `-O0` and `-O2`.
- The new runner, invoked with Python `-O`, passed RGB565/XRGB8888 drawing and
  system-reset checks on both ESP32 and ESP32-S3.
- Existing ESP32 clock/interrupt/core-release and CPENABLE/core/system-reset
  regressions passed.
- Existing ESP32 ST7789, square-ST7789 and ILI9341 panel checks passed at all
  four rotations, along with the four invalid-configuration rejection checks.
- Existing ESP32-C2/C3 ISA/IRQ checks passed before and after reset.
- Existing ESP32-S3 two-vCPU mapping checks passed all 64 remaps.
- All 28 installed `bin/` and `share/` files retained their pre-task SHA-256
  hashes. No installed or consumer-pinned runtime was replaced.

The ignored task directory retains build logs, source/product hashes, native
test logs, synthetic screenshots and the installed-runtime verification record.
These checks cover emulator behavior; no physical-device comparison was run.
