# ESP32 CYD buttons on I2C0

For a 16-bit expander, see [PCF8575 mode](#pcf8575-mode). The following
historical measurements apply to the eight-bit PCF8574.

The [extended regression](validation/esp32-pcf8574-ports-20261215.md)
passed 13 PCF configurations and 10 legacy UART key checks. It used
the [original model](validation/esp32-pcf8574-20261215.md) and added
all 256 switch combinations and an independent output test.

The [PowerManga guest diagnostic](validation/esp32-pcf8574-guest-20261215.md)
passed 22/22 checks. All eight commands reached the game, but the game
run failed its final task watchdog check during review of the boot log.

The [controller redraw benchmark](validation/esp32-pcf8574-render-20261215.md)
measured 12.41 µs per single-switch update after optimization, down from
201.19 µs in an isolated Pixman fixture. The 102 reference captures
matched. Guest I2C polling and SDL presentation were outside the timing.

The [PowerManga polling comparison](validation/esp32-pcf8574-polling-20261215.md)
found a 14.46% throughput loss with the five-tick sampling task in a
fixed scene, or 12.29% in pairs without warmup warnings. The separate
[disabled-panel comparison](validation/esp32-pcf8574-disabled-20261215.md)
showed no aggregate slowdown against the pre-PCF QEMU build.

The [key lookup and command-order checks](validation/esp32-pcf8574-keys-20261216.md)
cover overlapping key and mouse sources and changes on either side of
TRANS_START. Pin changes leave earlier bytes in the RX FIFO intact.
The [guest latency check](validation/esp32-pcf8574-latency-20261216.md)
observed all 22 transitions on both builds. The optimized build averaged
21.43 ms to filtered input, with a maximum of 25.77 ms.

The [matched game comparison](validation/esp32-pcf8574-game-20261216.md)
measured 40.33 updates/s without the sampler and 34.92 with it on the
optimized model. All 16 scenes matched. Four boots reported an IDLE0
watchdog warning during warmup. A concurrent workload affected the
first disabled-panel pair. The remaining pair showed 7.94% fewer
updates/s with the new build under higher system load. This single
pair leaves the disabled-panel result inconclusive.

## Starting the two windows

Use a build containing the PCF8574 button option. Keep the normal ROM,
flash, SD, audio and other application arguments. For a 320 × 240 ST7789,
include these display options in the existing command.

```sh
-M esp32,st7789=on,pcf8574-buttons=on -display sdl
```

For a native 240 × 240 ST7789 use the following options.

```sh
-M esp32,st7789=on,st7789-square=on,pcf8574-buttons=on -display sdl
```

The same input option works with `ili9341=on`. A non-modular CYD panel
is required. The default is off. With it off, the existing keyboard to
UART0 link and single LCD console remain in place. With it on, the board
omits that link entirely. The serial port itself stays available for
firmware logs. Do not send gameplay input through a serial backend during
a PCF test.

SDL enumerates both graphical consoles. The original LCD remains console
0, with its own 44-pixel RESET, BOOT and HOLD strip. The second console
is a 768 × 300 window called `pcf8574-buttons`. It uses the positions and
colors of PowerManga's `docs/hardware/buttons-layout.svg` front view.
The center shows the external switch levels, before the expander latch
and firmware filter. Other display backends can present consoles differently.

| Pin | Control | Host keys | Byte held alone with all ports released |
| --- | --- | --- | --- |
| P0 | Up | W or Up | `fe` |
| P1 | Down | S or Down | `fd` |
| P2 | Left | A or Left | `fb` |
| P3 | Right | D or Right | `f7` |
| P4 | Fire / Select | Space, Return or keypad Enter | `ef` |
| P5 | Upgrade | U | `df` |
| P6 | Pause | P | `bf` |
| P7 | Menu / Back | Escape | `7f` |

Both windows accept keys. Press the left, middle or right mouse button
on a cap to hold it. Each mouse button keeps its own selection until
released, even after dragging away. Holding W, Left and Space produces
`ea`. Releasing one alias leaves the switch down while another source
still holds it. Autorepeat cannot toggle a held input.

SDL leaves the pointer ungrabbed for these two consoles and releases
window-owned inputs on focus loss, minimize and hide. VM stop and system
reset clear the switch state. The LCD HOLD checkbox retains its BOOT
strap function and inhibits the switches until unchecked. The physical
BOOT control is independent. No extra reset button is drawn on the pad.

For QMP, target `device=pcf8574-buttons` and head 0 for pad pointer events
or a pad screendump. An untargeted pointer event or screendump still uses
the LCD. Untargeted key events use the pad. Send distinct down and up
events for each key with `input-send-event` to produce long or overlapping
holds. QMP coordinates use the inclusive range 0 through 32767 per axis.

## Device and firmware contract

The existing `TYPE_PCF8574` attaches to the child bus named `i2c` on
`/machine/soc/i2c0`, alongside the existing TMP105 at `0x48`. This
non-modular controller is on the SoC peripheral bus. The machine wires
the device and its eight GPIO inputs directly. No additional `-device`
argument is needed. The optional machine property `pcf8574-addr` accepts
7-bit addresses `0x20..0x27` or `0x38..0x3f`. Its default is `0x20`.
The firmware profile uses the first range. The second covers PCF8574A.
See the [NXP PCF8574 and PCF8574A data sheet](https://www.nxp.com/docs/en/data-sheet/PCF8574_PCF8574A.pdf).

Firmware owns CN1 SDA GPIO27, SCL GPIO22, the 100 kHz setting and I2C0.
There is no register index. Write a single `ff` data byte to release
all eight outputs, then receive a single byte for each sample. A zero in
the output latch keeps that pin low even after the switch opens. The
switch inputs are active low. No nINT connection is required. The target
poll period is 5 ms with 15 ms debounce and 250 ms stale release in
firmware. The emulated buttons supply raw levels only.

## Testing output devices on P0–P7

The output test uses a separate modular machine with one standalone
expander. The following options replace the CYD display and button
options for this test.

```sh
-M esp32,modular=on -device pcf8574,id=pcf-output,bus=/i2c0/i2c,address=0x20
```

The fixture attaches eight QTest receivers to the unnamed GPIO outputs
of `/machine/peripheral/pcf-output`. No keyboard, button console or
button GPIO wiring is involved. The test drives the ESP32 I2C0 registers.
It checks the GPIO transition sequence on each pin as well as the byte
read back. A zero drives the line low. A one releases it, so an external
sink can still hold the line low. The test simulates that load on P0.
These receivers measure digital transitions only. The CYD button window
continues to display external switch states.

## PCF8575 mode

Select one expander for the CYD button window. Both are off by default.
For a landscape ST7789, include these arguments in the usual launch command.

```sh
-M esp32,st7789=on,pcf8575-buttons=on,pcf8575-addr=0x20 -display sdl
```

Add `st7789-square=on` for a square panel, or use `ili9341=on` in place
of `st7789=on`. The board requires `modular=off`. The address defaults to
`0x20` and accepts seven-bit values from `0x20` through `0x27`. The PCF8574A
range is specific to the eight-bit option. The board rejects enabling
both button options because they share the same eight switches.

The LCD remains console 0. Use QMP device `pcf8575-buttons`, head 0, for
the controller pointer and screendumps. Untargeted key events use the
same mappings as the PCF8574. The panel omits its keyboard-to-UART0 link
when either expander is active. The center display shows the eight raw
switch levels before the output latch.

On I2C0, P00 through P07 correspond to Up, Down, Left, Right, Fire,
Upgrade, Pause and Menu in order. P10 through P17 have no switches.
All 16 pins start released. A zero in either latch byte holds the
corresponding pin low. To sample the switches, write `ff ff` once, then
read two bytes per sample. Send no register index. For example, with
only Fire held, the wire bytes are `ef ff`.

The [TI PCF8575 data sheet, section 8.1](https://www.ti.com/lit/ds/symlink/pcf8575.pdf)
describes the two-byte transfers. Each address phase starts at port 0.
Reads alternate port 0 and port 1. A complete write pair updates both
ports together. An unmatched final byte has no effect on the latch.
The ESP32 controller keeps the current byte position across END commands
until STOP or a repeated START. The model supplies digital levels for
polling. It omits nINT, electrical timing, and switch bounce.

Run the headless QTest suite with a fresh output directory.

```sh
python -B tools/test_esp32_pcf8575.py --qemu build/qemu-system-xtensa.exe --rom-dir pc-bios --out build/pcf8575-test
```

The suite drives I2C0 without guest firmware, checks all eight addresses,
paired transfers, reset, keyboard and pointer input, UART isolation and
the three CYD panel modes. A standalone `-device pcf8575` fixture on the
modular machine checks each GPIO output and external input. Run the
PCF8574 and legacy UART suites below for compatibility.

### Headless validation on 2026-12-20

The PCF8574 build at the start of this work rejected `pcf8575-buttons`
at machine configuration time. The existing ESP32 I2C controller already
supports multi-byte transfers. The new device (`27a9a01463`) and machine
wiring (`4199cde178`) leave that controller and the PCF8574 model unchanged.

The full offline Windows Xtensa build used SDL, Pixman, Slirp and gcrypt
with static linking. Its SHA-256 was
`ecf1d98470a99aab596a3bb75465fb73cc534da721e84478694dc7f48d7c9e49`.
Tests at `9370d5e1c5` passed 18 PCF8575 configurations, 13 PCF8574
configurations and 10 legacy keyboard-to-UART cases. Both switch sweeps
covered all 256 button combinations. All 108 PCF8574 reference captures
matched byte for byte. In 67 matched captures across expander modes,
differences were confined to the chip and pin labels.

These checks used QTest and QMP with the display backend disabled.
They do not measure guest latency or verify native SDL focus handling,
guest firmware or physical hardware.

The [subsequent PowerManga runs](validation/esp32-pcf8575-game-20261220.md)
cover the ordinary game, a separate guest input audit and its intermittent
enemy-count assertion during pause.

## Alternative expanders for a physical controller

For eight buttons, the **PCA8574** keeps the single-byte port format and
allows a 400 kHz bus. Choose a 16-line part if you need a second bank of
switches. The table gives the rated chip limit and the bus time for one
full input sample with the classic ESP32 as master.

| Expander | Lines | Chip limit | Release all pins | Read size | ESP32 bus time |
| --- | ---: | ---: | --- | ---: | ---: |
| [PCF8574 / PCF8574A](https://www.nxp.com/docs/en/data-sheet/PCF8574_PCF8574A.pdf) | 8 | 100 kHz | `ff` | 1 byte | 180 µs |
| [PCA8574 / PCA8574A](https://www.nxp.com/docs/en/data-sheet/PCA8574_PCA8574A.pdf) | 8 | 400 kHz | `ff` | 1 byte | 45 µs |
| [PCF8575](https://www.ti.com/lit/ds/symlink/pcf8575.pdf) | 16 | 400 kHz | `ff ff` | 2 bytes | 67.5 µs |
| [PCA9674 / PCA9674A](https://www.nxp.com/docs/en/data-sheet/PCA9674_PCA9674A.pdf) | 8 | 1 MHz | `ff` | 1 byte | 45 µs |
| [PCA9675](https://www.nxp.com/docs/en/data-sheet/PCA9675.pdf) | 16 | 1 MHz | `ff ff` | 2 bytes | 67.5 µs |

[Espressif specifies a maximum SCL of 400 kHz for the classic ESP32 master](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/i2c.html).
The estimates use the lower of the chip and controller limits. Count
nine clocks for the address and nine per data byte including ACK or NACK.
They exclude START, STOP, software overhead and clock stretching. At the
current 100 kHz setting a faster eight-bit chip still takes 180 µs.
Moving to 400 kHz saves about 135 µs per sample. The 5 ms poll and
15 ms debounce intervals still dominate the response time.

For the two-bank devices, handle P00–P07 in the first byte and P10–P17
in the second. Write both bytes at initialization and read both banks
per sample. Keep the current eight-button mapping in the first bank.
Check the exact package, address straps, 3.3 V operation and pull-ups
before substituting a component. In particular, the
[PCF8575C](https://www.ti.com/product/PCF8575C) requires a 4.5–5.5 V supply.

Match the firmware backend to the selected QEMU device. Multi-byte reads
of the PCF8574 repeat one port. Use PCF8575 mode for paired port reads.
The other chips in the table are hardware design options only.

## Source inspection and verification plan, 2026-12-15

The QEMU baseline was `a50c38bcfe21ca8ee0a13790518a8a6c657ace9c`.
The SDL opt-in is `4ed6962eb1`, board wiring is `c6004735ff`, and the
sketch revision is `5de90a8c22`. The source and test freeze is
`6a1cf61814bfa9042f791d9b01b86b3a84a0b5b5`, tree
`6056cf67224d4d46e03d3a75ef4133ece2300f7a`.
The existing PCF and controller sources are unchanged. The baseline had
no CYD expander wiring or separate button console. The panel keyboard
handler sent key-down bytes to UART0 and ignored normal key releases.

| Inspected input | SHA-256 |
| --- | --- |
| PowerManga `docs/hardware/buttons-layout.svg` | `cf856801512a0a1935186920b6191d9de57fb01e55e3026da25a977406a05987` |
| IDF 6.1.1 `esp_driver_i2c/i2c_master.c` | `379fd2327b476647d76f907aca797cd6b0a1d9d28317141dfba16614227ff08e` |
| IDF 6.1.1 `esp_hal_i2c/esp32/include/hal/i2c_ll.h` | `b06c0a07013a3cb1c60ad030e9d466bcc3c6f766f4e445bb8f4e80cd4f0bf191` |
| IDF 6.1.1 `soc/esp32/include/soc/soc_caps.h` | `cd01273b44fda2010a07dc3a6ccfca79942808eaec8b4c457549b43c0341b2d8` |

The classic ESP32 driver writes the TX FIFO at APB `0x6001301c` and reads
the RX FIFO through DPORT `0x3ff5301c`. Both map to the same controller
in `esp32_soc_add_periph_device`. The driver uses separate END and STOP
phases. The QEMU controller keeps a transfer open at END, sets END_DETECT
(bit 3), and finishes at STOP with TRANS_COMPLETE (bit 7). Checked address
NACK sets ACK_ERR (bit 10). Source 49 routes I2C0 to the interrupt matrix.

The controller executes commands synchronously. It ends the old transfer
on RSTART, ignores the READ ACK_VAL on the wire and does not check data
byte ACKs. The PCF model accepts writes and serves a fresh port value on
each receive. These limitations require separate evidence before changing
shared controller behavior. This setup cannot qualify physical SDA/SCL
routing, bus timing, nINT behavior or real contact bounce.

### Firmware-free checks

For a separately authorized, isolated build from the source freeze, use
the [offline Xtensa configuration](ESP32_INTEGRATION_PLAN_20261215.md)
with SDL and pixman. Keep local dependencies private and record the
source tree, dependency hashes and binary SHA-256. Run sequentially from
the same source export, using fresh output directories.

```sh
python -B tools/test_esp32_pcf8574.py --qemu build/qemu-system-xtensa.exe --rom-dir pc-bios --out build/pcf-test
python -B tools/test_esp32_keyboard_uart.py --qemu build/qemu-system-xtensa.exe --rom-dir pc-bios --out build/uart-test
```

The PCF suite covers six rejected configurations, one off-mode control,
five button configurations including both ST7789 sizes at `0x20`, and
the separate modular output configuration above.
It checks command completion, FIFO counts, END/STOP, interrupt levels
and clearing, address probes, NACK recovery, I2C1 isolation, multi-byte
latches and reads, repeated START, all eight keys, circular boundaries,
chords, releases, HOLD, reset, VM stop, LCD pixels and UART silence.
The UART suite separately checks legacy keys. A stopped CPU, erased
snapshot flash and local QMP suffice for these tests. Preserve the
per-case logs, screens and JSON, including failures, in the private test
directory. Share only reviewed summaries. These commands have no guest
or native SDL focus coverage.

### Separate SDL and guest checks

1. Under an approved interactive slot, verify two distinct SDL windows.
   Confirm that clicks near the circular edges, dragging off a cap,
   transferring focus between windows, minimizing and restoring release
   held inputs. Repeat on the 240 and 320 panels and verify RESET, BOOT
   and HOLD on the LCD. Inspect pad state and I2C samples together.
2. Use the firmware owner's frozen PCF-only diagnostic, with no UART
   injection. Record flash, ELF, SD if applicable and model hashes.
   Observe the address ACK, initial `ff` write, idle read, eight individual
   masks, diagonal plus Fire, partial release, full release and reset.
   Correlate the raw byte with filtered held, pressed and released masks.
   Hold through several polls and verify no repeat press. Test a short
   pulse, missing device, stale release and successful reinitialization
   in a separate bounded fault case.
3. Repeat the agreed menu and gameplay trace on the application build.
   Record polling times in the guest clock. A correct final menu alone
   cannot establish the input path. If a transaction fails, retain the
   exact command registers, FIFO counts and interrupt sequence and first
   reproduce that sequence without firmware.

Keep SDL and guest results separate from the firmware-free checks above.
