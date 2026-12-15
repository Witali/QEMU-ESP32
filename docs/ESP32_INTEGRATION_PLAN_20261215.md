# ESP32 integration plan, 15 December 2026

Starting point: local main `fd2db605f5`. Integrate in the order below.
Keep each model change independently reviewable. Record the actual checks
and any remaining limitations here. A clean text merge alone is insufficient.

| Step | Selected work | Acceptance checks |
| --- | --- | --- |
| 1 | SPI2 diagnostics through `994c13a4b1` | Host observer contracts. Preserve the A2 failure as evidence and leave runtime behavior unchanged. |
| 2 | DAC and mixer through `8a577b6ae5` | Native Xtensa build, FIFO, PCM, reset, I2S, MMIO, SPI and display regressions. Exclude subsequent SDL RAW experiments. |
| 3 | Espressif CCOUNT `08297e1c8e`, then stall release `79ab617755` | Check clock changes, compare timers and pending halt handling. Rebuild and exercise Xtensa. |
| 4 | Espressif interrupt status `d43f3ff9d2` | Adapt to local interrupt routing. Verify source levels, both CPU banks and reset. |
| 5 | C3 IRQ `5888c94c0c`, then ISA `968b34cb57` | Native RISC-V build, C3 interrupt fixture and shared-CPU regressions. |
| 6 | Investigate generic TCG `de4544f0bb` separately | Check invalidation and icount behavior. Require a dedicated reproducer and cross-target regression before integration. |

Retain the old PDM/DMA test as a regression reference. Do not import its
obsolete DAC implementation or the superseded Wi-Fi branch. Keep unqualified
changes isolated. This plan covers local integration only.

## Execution log

### 1. SPI2 diagnostics

Merged `994c13a4b1` in `5530a2db95`. The 46 self-contained Python cases in
`test_spi_assert_stop`, `test_spi_reset_pause` and `test_spi_literal` passed.
The two literal tests requiring the private A2 launch plan and frozen ELF
were excluded. No application guest ran. The [A2 result](ESP32_SPI_SPRITE_A2_RESULT.md)
identifies the display bus and the path that skipped completion. It does
not identify the writer or establish a root cause.

### 2. DAC and mixer

Integration commit `c4afcd661d` includes nine commits through `8a577b6ae5`.
The offline MinGW Xtensa build used an LF export checked against every Git
blob. Local dtc, keycodemapdb and patched slirp-win32 supplied dependencies.

```sh
./configure --disable-download --enable-gcrypt --enable-pixman --enable-sdl --enable-slirp --disable-werror --static --target-list=xtensa-softmmu --without-default-features
ninja -C build -j4 qemu-system-xtensa.exe
```

Executable SHA-256
`49fb32e8f14a592345b09e8096f1d1c6ed13abb0ee6880b84aa22e9f8719fd04`.
FIFO and timeline (178), PCM (54), DPORT reset (19) and I2S (89) passed.
The I2S runner used `--dac-timeline`. The initial IDF6 invocation rejected
the output directory before creating a VM. It requires an existing
`.build` parent and a fresh child directory.

With that path corrected and the identical executable, 274 MMIO checks,
1,845 SDSPI transfers and 88 full LCD comparisons passed. The display runs
covered all 12 combinations of panel and rotation. The SD and display
tests rejected five and four invalid configurations respectively. Merged
into main at `58ccdb5947`. The checks cover the emulated device and mixer.
They do not establish physical audio quality or game performance.
