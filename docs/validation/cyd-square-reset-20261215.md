# ST7789 square reset and DMA regression, 15 December 2026

Source `6eeb150f8059fb70595a731b9ab37a81355db56c`. The private MinGW
build recompiled the display translation unit and linked a separate
Xtensa executable with the unchanged objects from the step 4
[integration build](../ESP32_INTEGRATION_PLAN_20261215.md). The original
executable remained unchanged. No guest application or physical board
was involved. All four phases exited 0. Use the commands in
[the square display guide](../CYD_SQUARE.md) to reproduce the checks.

| Check | Passed |
| --- | ---: |
| Native frame comparator host cases | 3 |
| Square ST7789 | 26 screens × 4 rotations |
| Ordinary ST7789 | 7 screens × 4 rotations |
| ILI9341 | 7 screens × 4 rotations |
| Invalid startup combinations rejected | 4 |
| Modular dual SPI and legacy CYD MMIO | 2 |

All 160 LCD comparisons covered the complete visible pixel array. The
square tests checked the 240×284 console, guest offsets, hidden GRAM,
MSB-first RGB565 gradients in 24 chained DMA transfers, an odd-byte split,
sleep, display enable, inversion, backlight and both resets. After software
reset, exiting sleep and enabling the display restored the previous pixels.
After RESET, the test observed SPI2 reset state and checked the new RGB666
pixel at the selected startup rotation. BOOT changed GPIO0 and the boot
strap. HOLD and the gap before it were checked separately.

| Artifact | SHA-256 |
| --- | --- |
| Reference executable | `b996fd893f1a53a1e6d8b595d05666eafdade6db7bb0c5419672567347a081af` |
| Private build graph | `f853dc523480a65d2497bc04055646f09711b8b7718f5454d36414cefda33a7c` |
| Tested executable | `1cb49719b6519b7884afdf168fc49d65af126fb7bfadffed21c0eaecc9b49e69` |
| Upright gradient PPM | `9ed55645707d5b787f3086ae53e5fa1583e81112f536133ba1d67f4d923ecd0c` |
| Upright board reset PPM | `8065abc997f11eacbedbbe7a22a21a09bbf578ab6b0e262285536c07863efa8a` |
| Modular report | `3dcf56382a813f2311c2513338ecdcda7ba31bda9c315ae986c9cd58f3f17c9e` |
