# CYD SPI panel regression, 2026-12-15

Tested source `a5628f5fe605053b34d4bc676a63ef4a903d8c6d` on
`codex/cyd-square`, based on `cfed8030aabbe7de5a653f7e676ffb3e330cd5f9`.
The isolated LF checkout used local dtc, keycodemapdb and patched
slirp-win32 subprojects. The Windows executable SHA-256 was
`c60cf03fc85d62020ddaa795060f3e3eb522200dd1eddfc86beb9fb709d43975`.

```sh
./configure --disable-download --enable-gcrypt --enable-pixman --enable-sdl --enable-slirp --disable-werror --static --target-list=xtensa-softmmu --without-default-features
ninja -C build -j4 qemu-system-xtensa.exe
python -B tools/test_esp32_cyd_panel.py --qemu build/qemu-system-xtensa.exe --rom-dir pc-bios --out build/panel-test
python -B tools/test_esp_modules.py --soc esp32 --qemu-xtensa build/qemu-system-xtensa.exe --state-directory build/module-test
```

The build and both test scripts exited 0 on the first run.
QTest used synthetic flash, SPI2 MMIO, GPIO and QMP. Each screen check
compared the complete LCD pixel array and sampled the HOLD box separately.

| Machine | Console | Passing screen checks |
| --- | --- | --- |
| `esp32,st7789=on` | 320×284 | 7 |
| `esp32,st7789=on,st7789-square=on` | 240×284 | 8 |
| `esp32,ili9341=on` | 320×284 | 7 |

The square test supplied MADCTL 0x60 and checked offsets, swapped and
mirrored axes, split pixel transfers, reversed ranges, little-endian writes,
software reset and pointer input. ILI9341 checks included RDID4, B0 isolation
and RGB666 after reset. Missing ST7789 and simultaneous controllers were
rejected as expected. The existing dual-SPI and legacy CYD checks passed,
including LCD pixels and SD read/write with unchanged backing images.

These were synthetic command streams. No PowerManga guest, physical board,
DMA descriptor sequence or guest touchscreen was tested. The installed
emulator was unchanged.
