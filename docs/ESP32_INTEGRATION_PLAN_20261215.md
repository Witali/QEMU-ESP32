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
