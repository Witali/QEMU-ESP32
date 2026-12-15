#!/usr/bin/env python3
"""Firmware-free CYD SPI panel, viewport and pointer checks via QTest and QMP."""

import argparse
from contextlib import closing
from pathlib import Path
import struct
import subprocess
import sys
import time

sys.dont_write_bytecode = True
from test_esp32_idf6_compat import StoppedQTest, need
from test_esp32_keyboard_uart import QMP
from test_esp_modules import VM, port


RED, GREEN, BLUE = b'\xff\0\0', b'\0\xff\0', b'\0\0\xff'
R, G, B = b'\xf8\0', b'\x07\xe0', b'\0\x1f'


class Panel(StoppedQTest):
    soc, gpio = 'esp32', 0x3ff44000
    w, rd = StoppedQTest.write, StoppedQTest.read
    spi, level = VM.spi, VM.level

    def lcd(self, cmd, *chunks):
        self.level(2, False)
        self.spi(2, bytes([cmd]), 0)
        self.level(2, True)
        for chunk in chunks:
            reply = self.spi(2, chunk, 0)
        if chunks:
            return reply

    def draw(self, x, y, *chunks, end_x=None, end_y=None):
        self.lcd(0x2a, struct.pack('>HH', x, x if end_x is None else end_x))
        self.lcd(0x2b, struct.pack('>HH', y, y if end_y is None else end_y))
        self.lcd(0x2c, *chunks)

    def dma(self, data):
        """SPI2 MOSI on CS0, using real ESP32 linked descriptors in DRAM."""
        spi, desc, buf = 0x3ff64000, 0x3ffb0000, 0x3ffb1000
        need(0 < len(data) <= 4800, 'DMA transfer size')
        for offset in range(0, len(data), 4092):
            block = data[offset:offset + 4092]
            last = offset + len(block) == len(data)
            addr = desc + 16 * (offset // 4092)
            flags = (1 << 31) | (last << 30) | (len(block) << 12) | len(block)
            raw = struct.pack('<III', flags, buf + offset, 0 if last else addr + 16)
            self.command(f'write {buf + offset:#x} {len(block)} 0x{block.hex()}')
            self.command(f'write {addr:#x} 12 0x{raw.hex()}')
        self.w(spi + 0x1c, 1 << 27)
        self.w(spi + 0x28, len(data) * 8 - 1)
        self.w(spi + 0x34, 0x3e)
        self.w(spi + 0x104, (1 << 29) | (desc & 0xfffff))
        self.w(spi, 1 << 18)
        need(not self.rd(spi + 0x104) & (1 << 29), 'SPI2 TX DMA start still set')


def square_frame(vm, expected):
    """Native RGB565 stripes with different horizontal and vertical patterns."""
    vm.lcd(0x36, b'\x60')
    vm.lcd(0x3a, b'\x55')
    for first in range(0, 240, 10):
        data = bytearray()
        for y in range(first, first + 10):
            for x in range(240):
                r, g, b = x % 32, y % 64, (x // 32 + 8 * (y // 64)) % 32
                data.extend(struct.pack('>H', r << 11 | g << 5 | b))
                expected[x, y] = bytes((r * 255 // 31, g * 255 // 63, b * 255 // 31))
        vm.draw(0, first, end_x=239, end_y=first + 9)
        vm.dma(data)


def check(vm, qmp, mode, rotation):
    square, ili = mode == 'square', mode == 'ili9341'
    width = 240 if square else 320
    cols, rows = (240, width) if rotation in (90, 270) else (width, 240)
    hold = 170 if cols == 240 else 225
    identity = 0x28 if ili else 0x60
    expected = {}

    def screen(name, held=False, blank=False, inverted=False):
        path = vm.folder / (name + '.ppm')
        qmp.execute('screendump', filename=str(path))
        magic, size, depth, pixels = path.read_bytes().split(b'\n', 3)
        need((magic, size, depth) == (b'P6', f'{cols} {rows + 44}'.encode(), b'255')
             and len(pixels) == cols * (rows + 44) * 3, f'{mode}/{name} surface')
        lcd = bytearray(width * 240 * 3)
        for (x, y), rgb in (() if blank else expected.items()):
            # Rotate the expected guest pixels clockwise into console space.
            for turn in range(rotation // 90):
                x, y = (width if turn % 2 else 240) - 1 - y, x
            offset = (y * cols + x) * 3
            lcd[offset:offset + 3] = rgb
        if inverted:
            lcd = lcd.translate(bytes(reversed(range(256))))
        if pixels[:len(lcd)] != lcd:
            i = next(i for i, value in enumerate(lcd) if pixels[i] != value) // 3
            raise RuntimeError(f'{mode}/{name} mismatch at ({i % cols},{i // cols})')
        i = ((rows + 20) * cols + hold) * 3
        need(pixels[i:i + 3] == (b'\x9b\x35\x35' if held else b'\x20\x24\x2a'),
             f'{mode}/{name} HOLD')

    def click(x, y, states=(True, False)):
        events = [{'type': 'abs', 'data': {'axis': axis, 'value': (v * 32767 + n - 1) // n}}
                  for axis, v, n in [('x', x, cols - 1), ('y', y, rows + 43)]]
        events += [{'type': 'btn', 'data': {'button': 'left', 'down': down}}
                   for down in states]
        qmp.execute('input-send-event', events=events)

    vm.level(21, True)
    vm.level(15, False)
    vm.lcd(0x11)
    vm.lcd(0x29)
    if square:
        vm.draw(1, 2, b'\0\xfc', b'\0')
        expected[2, 238] = GREEN
        screen('power-on-rgb666')
    if ili:
        need(vm.lcd(0xd3, bytes(4)) == b'\0\0\x93\x41', 'ILI9341 RDID4')
        vm.lcd(0xb0, b'\0\x08')  # ST7789 little-endian bit has no effect.
    if square or ili:
        vm.lcd(0x36, bytes([identity]))
        vm.lcd(0x3a, b'\x55')
    # Legacy ST7789 intentionally starts without MADCTL or COLMOD writes.
    vm.draw(0, 0, R[:1], R[1:] + G + B, end_x=1, end_y=1)
    expected.update({(0, 0): RED, (1, 0): GREEN, (0, 1): BLUE})
    vm.draw(width - 1, 239, B + R, end_x=width)
    expected[width - 1, 239] = BLUE
    vm.draw(0, 240, G)
    vm.draw(320, 0, R)
    screen('edges')

    if square or ili:
        vm.draw(4, 5, R, end_x=5)
        vm.lcd(0x2c, G)
        expected[4, 5] = GREEN
        vm.lcd(0x36, bytes([identity ^ 0x80]))
        vm.draw(79, 8, R + G, end_x=80)
        if ili:
            expected[240, 8] = RED
        expected[239, 8] = GREEN
        vm.draw(319, 9, B)
        expected[0, 9] = BLUE
        vm.lcd(0x36, bytes([identity ^ 0x40]))
        vm.draw(7, 3, R)
        expected[7, 236] = RED
        vm.lcd(0x36, bytes([identity ^ 0x20]))
        vm.draw(11, 17, G)
        expected[17, 11] = GREEN
        vm.draw(240, 1, B)
        vm.draw(1, 320, B)
        screen('axes')
        vm.lcd(0x36, bytes([identity]))

    if not ili:
        vm.lcd(0xb0, b'\0\x08')
        vm.draw(6, 7, R[::-1] + B[::-1], end_x=7)
        expected.update({(6, 7): RED, (7, 7): BLUE})
        if square:
            vm.draw(1, 0, B[::-1], end_x=0)
            vm.lcd(0x36, b'\xe0')
            vm.draw(318, 10, R[::-1] + G[::-1], end_x=319)
            expected.update({(1, 10): RED, (0, 10): GREEN})
        screen('little-endian')

    if square:
        vm.lcd(0x21)
        screen('inverted', inverted=True)
        vm.lcd(0x20)
        vm.lcd(0x28)
        screen('display-off', blank=True)
        vm.lcd(0x29)
        screen('display-on')
        vm.lcd(0x10)
        screen('sleep-in', blank=True)
        vm.lcd(0x11)
        screen('sleep-out')
        vm.level(21, False)
        screen('backlight-off', blank=True)
        vm.level(21, True)
        screen('backlight-on')
    vm.lcd(0x01)
    if not square:
        expected.clear()
    screen('sleep', blank=square)
    vm.lcd(0x11)
    vm.lcd(0x29)
    if square:
        screen('software-reset-gram')
        # MV|MX|MY and RGB565 survive. RAMCTRL returns to MSB first.
        vm.lcd(0x2c, *([bytes(64)] * 2 + [bytes(30) + R + G]))
        expected[239, 0] = GREEN
        vm.draw(318, 2, R)
        expected[1, 2] = RED
    elif ili:
        vm.draw(1, 2, b'\0\xfc', b'\0')
        expected[2, 1] = GREEN
    else:
        vm.draw(1, 2, R)
        expected[1, 2] = RED
    screen('reset')
    click(hold, rows - 1)
    if cols == 240:
        click(160, rows + 20)  # Gap before HOLD, inside HOLD if scaled as 320.
    screen('outside')
    click(hold, rows + 20)
    screen('held', held=True)
    click(hold, rows + 20)
    screen('released')
    if square:
        # Four guest rotations used by the Adafruit 240x240 driver. These
        # offsets belong to the guest, independent of the console rotation.
        for madctl, x, y, corner in [(0xc0, 0, 80, (239, 0)),
                                     (0xa0, 80, 0, (239, 239)),
                                     (0x00, 0, 0, (0, 239)),
                                     (0x60, 0, 0, (0, 0))]:
            vm.lcd(0x36, bytes([madctl]))
            vm.draw(x, y, G)
            expected[corner] = GREEN
            screen(f'guest-{madctl:02x}')
        square_frame(vm, expected)
        screen('dma-24-stripes')
        # A split RGB565 pixel crosses two DMA transactions. Hidden columns
        # still consume their 80 pixels before the first pixel of the next row.
        vm.draw(239, 20, end_x=319, end_y=21)
        vm.dma(R[:1])
        vm.dma(R[1:] + G * 80 + B)
        expected[239, 20] = RED
        expected[239, 21] = BLUE
        screen('dma-hidden-columns')
        vm.lcd(0x36, b'\x40')
        vm.draw(5, 239, end_x=6, end_y=240)
        vm.dma(R + G + B + B)
        expected[239, 5] = RED
        expected[239, 6] = GREEN
        screen('dma-hidden-rows')
        for down, strap in [(True, 0x0f), (False, 0x12)]:
            click(90, rows + 20, (down,))
            need(vm.rd(vm.gpio + 0x38) == strap, 'BOOT strap')
            need(vm.rd(vm.gpio + 0x3c) & 1 == int(not down), 'BOOT GPIO0')
        need(vm.rd(0x3ff64034) == 0x3e, 'SPI2 pin state before RESET')
        click(10, rows + 20)
        deadline = time.monotonic() + 2
        while vm.rd(0x3ff64034) != 6:
            need(time.monotonic() < deadline, 'RESET did not reset SPI2')
            time.sleep(.01)
        expected.clear()
        screen('board-reset')
        vm.level(21, True)
        vm.level(15, False)
        vm.lcd(0x11)
        vm.lcd(0x29)
        vm.draw(7, 19, b'\xfc\0\0')
        expected[19, 232] = RED
        screen('board-reset-orientation')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for flag in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + flag, type=Path, required=True)
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    flash = out / 'synthetic-flash.bin'
    flash.write_bytes(b'\xff' * (4 * 1024 * 1024))
    base = [str(args.qemu.resolve()), '-L', str(args.rom_dir.resolve()), '-accel', 'qtest',
            '-drive', f'file={flash},if=mtd,format=raw,snapshot=on', '-display', 'none',
            '-serial', 'none', '-monitor', 'none', '-nic', 'none', '-qtest', 'stdio',
            '-qtest-log', 'none', '-M']
    for machine, error in [
            ('esp32,lcd-rotation=90', b'lcd-rotation requires st7789=on or ili9341=on'),
            ('esp32,st7789=on,lcd-rotation=45', b'lcd-rotation must be 0, 90, 180 or 270'),
            ('esp32,st7789-square=on', b'st7789-square requires st7789=on and modular=off'),
            ('esp32,ili9341=on,st7789=on', b'ili9341 requires st7789=off and modular=off')]:
        result = subprocess.run(base + [machine], input=b'', capture_output=True, timeout=5)
        need(result.returncode == 1 and error in result.stderr, f'expected rejection of {machine}')
        print('PASS rejected', machine)
    for mode, machine in [('legacy', 'esp32,st7789=on'),
                          ('square', 'esp32,st7789=on,st7789-square=on'),
                          ('ili9341', 'esp32,ili9341=on')]:
        for rotation in (0, 90, 180, 270):
            option = machine + (f',lcd-rotation={rotation}' if rotation else '')
            folder = out / (f'{mode}-{rotation}' if rotation else mode)
            folder.mkdir()
            p = port()
            cmd = base + [option, '-qmp', f'tcp:127.0.0.1:{p},server=on,wait=off']
            with closing(Panel(cmd, folder)) as vm:
                vm.read(0x3ff4001c)  # MMIO round trip before connecting to QMP.
                with closing(QMP(p)) as qmp:
                    check(vm, qmp, mode, rotation)
            need(not vm.errors, f'{mode} QTest cleanup failure')
            print('PASS', option)


if __name__ == '__main__':
    main()
