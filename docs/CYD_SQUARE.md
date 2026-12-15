# Native square SPI display on ESP32 CYD

Select the LCD when starting QEMU. The default ST7789 attachment without
`st7789-square=on` remains 320×240. ILI9341 remains a separate 320×240
controller option. No square ILI9341 glass is assumed.

```sh
-M esp32,st7789=on,st7789-square=on,lcd-rotation=0
```

## Module identification

The [Temu 1.3-inch listing](https://www.temu.com/il-en/1-3-inch-tft-display-module-color-lcd-screen-240x240-st7789-spi-interface-with-10pcs---wires-g-606860035881250.html)
identifies a seven-pin SPI ST7789 module with 240×240 pixels in a 23.4 mm
square. It does not establish the RAM offset, glass polarity, a touch
controller or a reliable pin map. Match those separately before using a
physical module. This model uses CYD SPI2 with DC on GPIO2, chip select
on GPIO15 and backlight on GPIO21. It does not simulate an arbitrary
breakout's wiring or electrical characteristics.

The [ST7789V controller specification](https://device.report/m/5ff8d197f4392440a41b255070dcc3e2135c708ede3b65ce5dde730be9b76fd9)
distinguishes the 240×320 RAM from the glass. See sections 9.1.2, 9.1.28,
9.1.32 and 9.2.1 for software reset, orientation, pixel format and byte
order. The model stores RGB666 at RGB565 precision. It does not reproduce
analog behavior or enforce the controller's initialization delays.

## Guest address windows

These four windows follow the square case of the
[Adafruit ST7789 driver](https://github.com/adafruit/Adafruit-ST7735-Library/blob/master/Adafruit_ST7789.cpp).
The last column is the destination of the first pixel at host rotation 0.
The guest supplies these inclusive coordinates. Applying a second gap
inside QEMU would shift valid content off the glass.

| MADCTL | CASET | RASET | First pixel |
| --- | --- | --- | --- |
| `0xc0` | 0–239 | 80–319 | (239, 0) |
| `0xa0` | 80–319 | 0–239 | (239, 239) |
| `0x00` | 0–239 | 0–239 | (0, 239) |
| `0x60` | 0–239 | 0–239 | (0, 0) |

PowerManga display source `202bc9229068d1efe45a5b915f111c7d128c7895`
uses the final row. Its `boards/cyd2usb/board.h` and
`components/pm_platform/display/pm_lcd.c` select swapped axes, mirror X,
no mirror Y, zero gap and inversion off. The application sends MSB-first
RGB565. Host rotation 0, 90, 180 or 270 degrees applies after guest
addressing. The LCD occupies the first 240 rows of the 240×284 console.
RESET, BOOT and HOLD stay upright below it. The pointer targets these
controls only. No guest touch controller is attached.

## Validation procedure

Run from the source root with a fresh output directory for each suite.
Use the [offline build settings](validation/cyd-panels-20261215.md) for
the private Xtensa executable. The [reset and DMA results](validation/cyd-square-reset-20261215.md)
cover all 160 screen comparisons on the updated model.

```sh
python -B tools/test_check_cyd_square_frame.py
python -B tools/test_esp32_cyd_panel.py --qemu build/qemu-system-xtensa.exe --rom-dir pc-bios --out build/square-check
python -B tools/test_esp_modules.py --soc esp32 --qemu-xtensa build/qemu-system-xtensa.exe --state-directory build/square-modules
```

The panel fixture drives 24 ten-row RGB565 transfers of 4,800 bytes each
through SPI2, with two DMA descriptors per stripe. It also splits a pixel
between transactions, checks hidden addresses and compares the full LCD.
It exercises guest and host rotations, sleep, inversion, display enable,
backlight, software reset, BOOT strap and GPIO0, HOLD and board reset.

The [native guest result](validation/cyd-native-guest-20261215.md)
records the earlier integration executable's 33 successful checks.
For an application run retain the guest runner's SD, audio and clock
options and append `,st7789-square=on` to its existing ST7789 machine.
Pin the square package from application `712c3fb`. The source inputs
observed on 2026-12-15 have the following SHA-256 digests.

| Input | SHA-256 |
| --- | --- |
| Square Flash | `cf71c2368e241e87e2b57a32bea2fd90a3afac84f6df94c77912b24041f3f04d` |
| Game-only SD | `ef2bf57543fa1eb31fe0edfc5bcd8684961d98ce810b86030fef52607535efe0` |

For the pixel comparison capture an upright, complete game frame after
the last stripe. Match the reference by guest state and frame, independent
of host wall time. Use either an independently obtained guest RGB565
frame or a same-frame 320×284 console running the same square firmware.
An unrelated historical screenshot cannot establish equality.

```sh
python -B tools/check_cyd_square_frame.py --native native.ppm --wire guest.rgb565
python -B tools/check_cyd_square_frame.py --native native.ppm --legacy matched.ppm
```

The native input must include all 44 control rows. Only the reference
reader accepts a 320-pixel stride. The comparison counts mismatches in
the black margins (0–5 and 234–239), header (6–21), unscaled game field
(22–205, source columns 8–247) and footer (206–233). It rejects a blank
field and nonblack margins. Menus and movies require separate state
checks. Record boot, menu, input, game and reset evidence independently
of the pixel comparison. No physical validation is implied.
