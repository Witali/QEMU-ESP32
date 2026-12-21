# Composable ESP board peripherals

Board wiring lives in `configs/boards/*.json`. A profile instantiates native
QEMU devices on the SoC's existing SPI/I2C controllers. SPI transactions reach a
module only when the guest GPIO matrix or IO_MUX connects the corresponding
SCK/MOSI signals to its pins and its CS is asserted. MISO requires the matching
input route. I2C modules check SCL/SDA output routes before acknowledging.
Changing the profile requires corresponding guest firmware pin assignments.

The historical machines remain available:

- `-M esp32,st7789=on,sdspi=on` retains CYD GPIO CS15/D/C2/backlight21 and SD CS5,
  its controls, UART keyboard integration, and the original direct attachments.
- `-M esp32c3` retains the original 72x40 SSD1306 attachment and legacy GPIO behavior.
- `-M esp32c2` retains the Small TV default panel and wiring.

The profile compiler explicitly enables modular mode: `esp32,modular=on` or
`esp32c2/esp32c3,default-peripherals=off`. GPIO routing checks apply to those
profiles. Devices are composed at startup; live hotplug is unsupported.

## UART receive pacing for tests

For bulk test input on the classic ESP32, append this pair of arguments
to the usual QEMU command. In PowerShell, quote the entire second argument.

```sh
-global 'driver=esp_soc.uart,property=fast-rx,value=on'
```

The long form is required because the device name contains a dot. This
setting applies to all matching UARTs from startup. It lets the backend
refill each free RX FIFO slot immediately. The FIFO still holds 128 bytes.
Keep normal guest baud negotiation, flow control and integrity checks.
TX, CPU clocks and the guest's baud-derived RX idle timeout are unchanged.

Omit the option or use `value=off` for the original pacing, including ROM
serial downloads and timing-sensitive work. Filling the FIFO then blocks
further input for 1,280 bit times at the modeled baud. A timeout due by
that deadline moves to 10 ms after it. Fast RX skips this hold and its
timeout adjustment. Neither mode measures physical UART or CPU speed.

Run the firmware-free TCP and MMIO regression in a fresh directory.
Optionally pass `--baseline` with a pre-change executable for comparison.

```sh
python -B tools/test_esp32_uart_rx.py --qemu build/qemu-system-xtensa.exe --rom-dir pc-bios --out build/uart-rx-test
```

## CYD display options

Choose one direct SPI2 attachment at startup. Add `,sdspi=on` independently
when the guest needs the SD slot. The two new options require modular mode off.

| Machine option | LCD pixels | Console with controls | Addressing |
| --- | --- | --- | --- |
| `-M esp32,st7789=on` | 320×240 | 320×284 | Existing landscape coordinates |
| `-M esp32,st7789=on,st7789-square=on` | 240×240 | 240×284 | ST7789, MADCTL `0x60` for upright RGB |
| `-M esp32,ili9341=on` | 320×240 | 320×284 | ILI9341, MADCTL `0x28` for upright colors on BGR glass |

### Startup orientation

Append `lcd-rotation=0`, `90`, `180` or `270` to the machine options to
rotate the visible LCD clockwise. Omit the option for the original orientation
shown in the table. Save the option in the launch command to reuse it on
every start. A guest reset or panel software reset preserves this setting.

```sh
-M esp32,st7789=on,lcd-rotation=90
-M esp32,st7789=on,st7789-square=on,lcd-rotation=180
-M esp32,ili9341=on,lcd-rotation=270
```

At 90° or 270° the rectangular LCD becomes 240×320 and the complete console
is 240×364. The square LCD stays 240×240 with a 240×284 console at every
angle. Rotation applies after MADCTL and cropping. Guest address windows,
pixel data and UART key mappings are unchanged.

### Controls and addressing

The last 44 console rows contain upright RESET, BOOT and HOLD. Absolute pointer
events operate those controls. The LCD has no guest touchscreen attached.
Keyboard input still goes to UART0. Screenshots include the controls.

Both opt-ins use 240 columns and 320 rows of GRAM at reset. MADCTL MV
exchanges the axes. In landscape, CASET addresses 0–319 and RASET 0–239,
inclusive. RAMWR starts at the selected window origin. MX and MY change
where subsequent writes land. Existing pixels stay in place.

The square aperture shows landscape x=0–239 and y=0–239 without resampling.
Use zero offsets with MADCTL `0x60`. With `0xe0`, columns 80–319 map to
visible x=239–0. A guest that sends 320 columns still advances through the
hidden 80. Set the guest layout to 240×240 to keep all content visible.
The existing modular `visible-width` crop keeps its original orientation.

The square ST7789 starts in RGB666 after power-on or a board reset.
Write COLMOD `0x55` before sending RGB565. Software reset retains the
pixels, MADCTL and COLMOD, resets byte order and address windows, and
blanks the LCD until sleep exit and display enable. See the
[square panel profiles and checks](docs/CYD_SQUARE.md).

The ILI9341 subset supports software reset, sleep, display enable, inversion,
address windows, MADCTL, pixel format, RAMWR and RDID4 (`00 00 93 41`).
It accepts MSB-first RGB565 (COLMOD `0x55`) and three-byte RGB666 (reset
format), reduced to RGB565 for storage. Command B0 does not select
little-endian pixels on this controller. GRAM readback, scrolling, gamma
and analog panel timing are outside this subset.

See the [ST7789V specification](https://dl.espressif.com/dl/schematics/ST7789V_SPEC_V1.0.pdf)
and [ILI9341 specification](https://cdn-shop.adafruit.com/datasheets/ILI9341.pdf).
Run the firmware-free regression with a fresh output directory.

```sh
python -B tools/test_esp32_cyd_panel.py --qemu build/qemu-system-xtensa.exe --rom-dir pc-bios --out build/panel-test
```

## ESP32-C3 SuperMini switches

Use `-M esp32c3,default-peripherals=off,supermini-buttons=on` for a
board with six normally open switches to ground. The legacy OLED uses
GPIO5, so the machine rejects the combination with default peripherals.
Without this option the GPIO inputs keep their previous behavior.

| Function | GPIO | Keys |
| --- | ---: | --- |
| Up | 0 | Up, W |
| Down | 1 | Down, S |
| Left | 3 | Left, A |
| Right | 4 | Right, D |
| Fire | 5 | Space, Return, keypad Enter |
| Upgrade | 20 | X, U, Escape |

Each key asserts a low level until the last alias is released. The idle mask
is `0x0010003b` at GPIO_IN, address `0x6000403c`. Stopping or resetting the
machine releases all switches. This models sampled levels only. The guest
handles debounce, repeat and the meaning of each switch.

For the associated SPI2 ST7789, use SCK6, MOSI7, D/C21 and reset10.
Keep CS asserted and the backlight externally powered. Set the child
properties `square=true`, `lcd-rotation=90`, `panel-inverted=true`,
`controls=false` and `external-buttons=true`. This puts MADCTL 0 upright
and routes keys through the switch handler, with SDL focus-loss release.
A QMP screendump contains exactly 240 by 240 pixels.

## SDL window size

Set `QEMU_SDL_WINDOW_SCALE` to an integer from 1 through 4 to multiply
the initial window dimensions. The default is 1. A value of 3 opens a
720×720 window for a 240×240 display. The guest surface and screenshots
keep their original resolution. Use Ctrl+Alt+U to return to native size or
Ctrl+Alt+F to toggle full screen. Other display backends ignore this hint.

## Available buses and modules

| SoC | External hardware SPI | I2C |
|---|---|---|
| ESP32-C2 | SPI2 | I2C0, 16-byte FIFO |
| ESP32-C3 | SPI2 | I2C0, 32-byte FIFO |
| ESP32 | SPI2 (HSPI), SPI3 (VSPI) | I2C0, I2C1 |

SPI0/SPI1 belong to flash/cache and cannot be selected as external buses.
The compiler rejects nonexistent buses, flash-reserved GPIOs, conflicting pin
roles, duplicate IDs, and duplicate I2C addresses. Original ESP32 input-only
GPIO34–39 are accepted for MISO, not outputs.

`esp-spi-module` wraps any compiled SSI peripheral. The supplied examples use
ST7789 and `sd` (an SSI SD adapter plus an SD card). `esp-i2c-module` wraps a
compiled I2C slave; the OLED examples use SSD1306. Child `properties` are checked
by QEMU's existing device model. Adding a controller model still requires its
QEMU implementation; a JSON name alone does not emulate new hardware.

SPI nodes use `sck`, `mosi`, optional `miso`, `cs`, `dc`, `reset`, `backlight`.
`cs: -1` means physically always selected and is allowed only on an exclusive
bus. Devices sharing SPI require separate CS GPIOs; SCK/MOSI/MISO may be shared.
CS may be driven by ordinary GPIO or routed hardware CS. D/C and reset connect
to the child model's named inputs. ST7789 brightness accepts GPIO levels and
the modeled C2 LEDC average duty, with `backlight_active_low` when needed.
`wired-bytes` and `dropped-bytes` are read-only QOM diagnostics on SPI sockets.

I2C nodes use `scl`, `sda`, and a 7-bit `address`. Relative SD `image` paths are
resolved relative to the profile file. SD backends always use `snapshot=on`;
guest sector writes work but do not change the backing image.

## Example profiles

| Profile | Wiring |
|---|---|
| `small-tv-c2.json` | Stock ST7789: SPI2 SCK4/MOSI6/D-C5/reset1/backlight18, CS=-1 |
| `small-tv-c2-sd.json` | SPI2 shared by LCD CS3 and SD CS10/MISO2 |
| `c3-oled.json` | SSD1306 72x40 at 0x3c, SDA5/SCL6 |
| `esp32-dual-spi.json` | ST7789 on SPI2 14/13/CS15; SD on SPI3 18/23/19/CS5 |

The stock Small TV firmware does **not** drive LCD CS3 or use an SD card. To
run the shared profile, modify the firmware and physical LCD CS wiring.

```powershell
# From C:\Work\QEMU-ESP32; Python may also be supplied explicitly.
.\run-small-tv-esp32c2.ps1 -Firmware reconstructed `
  -HardwareProfile .\configs\boards\small-tv-c2.json
.\test-small-tv-esp32c2.ps1 -TestSeconds 60 `
  -HardwareProfile .\configs\boards\small-tv-c2.json

# Generic launcher: flash is a complete image, SD uses its own snapshot.
.\run-esp-board.ps1 -HardwareProfile .\configs\boards\c3-oled.json `
  -FlashImage C:\path\c3-flash.bin -Display sdl
```

For SD examples, create `.cache/esp-boards/sd.img` or set `image` to an existing
raw SD image. For generic C2 launches, pass `-RomDirectory` with a genuine
`esp32c2-rev200-rom.bin`. `run-small-tv-esp32c2.ps1 -Action prepare` creates this
ROM from the official ESP-IDF ELF. C2 clock guests need the fixed `icount`
arguments and synthetic network settings supplied by the Small TV launcher;
the generic launcher defaults to no network. No physical serial port is used.

## Regression checks

```powershell
python tools/test_esp_modules.py `
  --c2-rom-dir .cache/small-tv-c2/clock-original
```

This starts paused, headless VMs and drives real controller MMIO through QTest.
It checks shared LCD/SD on C2 and C3, separate SPI2/SPI3 on ESP32, hardware CS
isolation, wrong SCK/MISO rejection, command/address phases, SD initialization
and 512-byte sector write/read, snapshot isolation, and OLED on alternate
GPIO8/9 with NACK for an incorrect SCL route. It also tests the historical CYD
SPI LCD/SD attachments and SD idle-high behavior. Pass `--qemu-riscv` and
`--qemu-xtensa` to test build executables before installation. Its state directory
contains disposable test disks, flash images, QTest logs, and a JSON report;
all test VMs are stopped.

These are transaction-level controller models. SPI bit banging, electrical
timing, signal integrity, arbitrary peripheral IRQ wiring, power consumption,
RF, and full machine migration are outside their scope. The unchanged CYD/C3
guest boot regressions and Small TV NTP tests are recorded in the sibling
yoRadio repository under `Small_TV/qemu/`.

To repeat guest boot checks with the unchanged existing images:

```powershell
python tools/test_esp_legacy.py `
  --cyd-build ..\yoRadio\idf\esp32-cyd2usb-minimal\build `
  --c3-build ..\yoRadio\idf\esp32c3-oled-native\build-production `
  --c3-profile configs/boards/c3-oled.json
```

The CYD snapshot used here has no provisioned NVS. Its existing NVS/SPIFFS,
Wi-Fi initialization and DAC warnings remain possible in this isolated boot
test. The minimal image has a black LCD area in both the previous and new
binaries; console controls contribute its nonzero pixels. Boot/console
comparison and separate LCD/SD MMIO checks establish compatibility of those
paths; this is not a successful CYD application-screen or radio-playback test.
To compare screenshots with a previous binary, add `--baseline-xtensa` before
installing the replacement. Network/audio validation remains separate.
