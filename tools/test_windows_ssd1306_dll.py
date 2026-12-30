#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Always-on SSD1306 pixel/protocol checks, inside the qualified process owner.

The same oracle accepts a built-in host or an explicitly supplied paired DLL.
Address straps/collisions are a separate acceptance family.
"""
import argparse
from contextlib import closing
import hashlib
import json
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_esp32_cyd_panel import Panel
from test_esp32_idf6_compat import need
from test_esp32_keyboard_uart import QMP
from test_esp_modules import port
from test_windows_pcf_dll import cli

DESCRIPTION = b'SSD1306 I2C OLED DLL control'


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


class Writer:
    """Use the two actual controller contracts, including their distinct opcodes."""

    def __init__(self, vm, machine):
        self.vm = vm
        if machine == 'esp32':
            self.base, self.fifo, self.start, self.stop = 0x3ff53000, 0x6001301c, 0, 3 << 11
        else:
            need(machine == 'esp32c3', 'Unsupported controller')
            self.base, self.fifo, self.start, self.stop = 0x60013000, 0x6001301c, 6 << 11, 2 << 11
        self.transactions = 0

    def send(self, address, payload):
        need(0 < len(payload) <= 30, 'I2C FIFO fixture bound')
        vm, base = self.vm, self.base
        vm.write(base + 0x18, 3 << 12)
        vm.write(base + 0x18, 0)
        vm.write(base + 0x24, 0xffffffff)
        vm.write(base + 0x28, (1 << 7) | (1 << 10))
        for value in bytes([address << 1]) + payload:
            vm.write(self.fifo, value)
        need((vm.read(base + 8) >> 18) & 63 == len(payload) + 1, 'I2C TX FIFO count')
        commands = [self.start, (1 << 11) | (1 << 8) | (len(payload) + 1), self.stop]
        for index, command in enumerate(commands):
            vm.write(base + 0x58 + 4 * index, command)
        vm.write(base + 4, 0x30)
        need(vm.read(base + 4) == 0x10, 'I2C start did not complete')
        need(vm.read(base + 0x20) == 1 << 7 and vm.read(base + 0x2c) == 1 << 7,
             'I2C ACK/completion status')
        for index, command in enumerate(commands):
            need(vm.read(base + 0x58 + 4 * index) == command | (1 << 31), 'I2C command completion')
        need(vm.read(base + 8) & ((63 << 18) | (63 << 8) | 16) == 0, 'I2C FIFO/bus state')
        vm.write(base + 0x24, 0xffffffff)
        need(vm.read(base + 0x20) == vm.read(base + 0x2c) == 0, 'I2C interrupt clear')
        self.transactions += 1

    def command(self, address, *values):
        self.send(address, bytes([0]) + bytes(values))

    def data(self, address, values):
        for offset in range(0, len(values), 29):
            self.send(address, bytes([0x40]) + values[offset:offset + 29])


def set_byte(points, column, page, value):
    """Place fixture bytes at explicit GDDRAM coordinates, without an address sequencer."""
    for bit in range(8):
        point = column, page * 8 + bit
        points.discard(point)
        if value & (1 << bit):
            points.add(point)


def bitmap(width, height, points, magnify=1):
    raw = bytearray(width * height * magnify * magnify * 3)
    stride = width * magnify
    for x, y in points:
        need(0 <= x < width and 0 <= y < height, 'Golden pixel outside fixture')
        for dy in range(magnify):
            for dx in range(magnify):
                offset = ((y * magnify + dy) * stride + x * magnify + dx) * 3
                raw[offset:offset + 3] = b'\xff\xff\xff'
    return raw


def screen(qmp, folder, tag, width, height, points, *, device=None, magnify=1):
    path = folder / (tag + '.ppm')
    qmp.execute('screendump', filename=str(path), **({'device': device} if device else {}))
    need(path.stat().st_size <= 2 * 1024**2, 'PPM output bound')
    header, size, depth, actual = path.read_bytes().split(b'\n', 3)
    need((header, size, depth) == (b'P6', f'{width * magnify} {height * magnify}'.encode(), b'255'),
         'SSD1306 console geometry/format')
    need(actual == bitmap(width, height, points, magnify), 'SSD1306 pixel mismatch: ' + tag)


def exercise(command, folder, machine, *, legacy=False):
    folder.mkdir()
    qmp_port = port()
    settings = machine if legacy else (machine + (',modular=on' if machine == 'esp32' else ',default-peripherals=off'))
    command += ['-M', settings, '-accel', 'qtest', '-qtest', 'stdio', '-qtest-log', 'none',
                '-qmp', f'tcp:127.0.0.1:{qmp_port},server=on,wait=off']
    if not legacy:
        command += ['-device', 'ssd1306,id=oled-a,bus=/i2c0/i2c,address=0x3c,magnify=1',
                    '-device', 'ssd1306,id=oled-b,bus=/i2c0/i2c,address=0x3d,visible-width=16,visible-height=8,column-offset=4,magnify=2']
    checks = []
    with closing(Panel(command, folder)) as vm:
        writer = Writer(vm, machine)
        vm.read(writer.base + 4)
        with closing(QMP(qmp_port)) as qmp:
            if legacy:
                need(machine == 'esp32c3', 'Legacy panel is the actual C3 board workflow')
                screen(qmp, folder, 'legacy-reset', 72, 40, set(), magnify=4)
                writer.command(0x3c, 0xa1, 0xc8, 0xaf, 0xb0, 0x0c, 0x11)
                writer.data(0x3c, b'\x81\x42')
                writer.command(0x3c, 0xb4, 0x03, 0x16)
                writer.data(0x3c, b'\x80')
                expected = {(0, 0), (0, 7), (1, 1), (1, 6), (71, 39)}
                screen(qmp, folder, 'legacy-72x40-offset28', 72, 40, expected, magnify=4)
                checks.append('C3-default-72x40-offset28-magnify4')
            else:
                a = dict(device='oled-a')
                b = dict(device='oled-b', magnify=2)
                points = set()
                screen(qmp, folder, 'initial-a', 128, 64, points, **a)
                screen(qmp, folder, 'initial-b', 16, 8, points, **b)
                for address in (0x3c, 0x3d):
                    # A1/C8 establish direct segment/COM coordinates for the fixtures.
                    writer.command(address, 0xa1, 0xc8, 0xa6, 0xa4, 0xaf)
                writer.send(0x3c, b'\x80\xb0\x80\x01\x80\x10\x40\x05\x82')
                set_byte(points, 1, 0, 0x05)
                set_byte(points, 2, 0, 0x82)
                screen(qmp, folder, 'page-control-bytes', 128, 64, points, **a)
                screen(qmp, folder, 'isolated-b', 16, 8, set(), **b)
                checks += ['page-addressing', 'Co-control-bytes', 'two-address-isolation']

                writer.command(0x3c, 0x20, 0)
                writer.send(0x3c, b'\x00\x21\x04')
                writer.send(0x3c, b'\x00\x07')
                writer.command(0x3c, 0x22, 1, 1)
                writer.data(0x3c, b'\x0f\xf0')
                set_byte(points, 4, 1, 0x0f)
                set_byte(points, 5, 1, 0xf0)
                screen(qmp, folder, 'partial-command', 128, 64, points, **a)
                checks.append('command-parameters-across-STOP')

                writer.command(0x3c, 0x20, 0, 0x21, 0, 7, 0x22, 2, 3)
                data = bytes([1 << i for i in range(8)] + [255 ^ (1 << i) for i in range(8)])
                writer.data(0x3c, data[:5])
                writer.data(0x3c, data[5:])
                for i in range(8):
                    set_byte(points, i, 2, 1 << i)
                    set_byte(points, i, 3, 255 ^ (1 << i))
                screen(qmp, folder, 'horizontal-split-data', 128, 64, points, **a)
                checks.append('horizontal-page-wrap-and-split-data')

                writer.command(0x3c, 0x20, 1, 0x21, 4, 5, 0x22, 4, 5)
                writer.data(0x3c, b'\x81\x42\x24\x18')
                for column, page, value in ((4, 4, 0x81), (4, 5, 0x42), (5, 4, 0x24), (5, 5, 0x18)):
                    set_byte(points, column, page, value)
                screen(qmp, folder, 'vertical-wrap', 128, 64, points, **a)
                checks.append('vertical-page-wrap')

                writer.command(0x3d, 0xb0, 0x04, 0x10)
                writer.data(0x3d, b'\x81\x42')
                b_points = {(0, 0), (0, 7), (1, 1), (1, 6)}
                screen(qmp, folder, 'offset-and-scale-b', 16, 8, b_points, **b)
                screen(qmp, folder, 'isolated-a', 128, 64, points, **a)
                checks.append('per-instance-geometry-offset-magnification')

                writer.command(0x3c, 0xa0)
                screen(qmp, folder, 'segment-remap', 128, 64, {(127 - x, y) for x, y in points}, **a)
                writer.command(0x3c, 0xa1, 0xc0)
                screen(qmp, folder, 'COM-remap', 128, 64, {(x, 63 - y) for x, y in points}, **a)
                writer.command(0x3c, 0xc8, 0xa7)
                all_pixels = {(x, y) for x in range(128) for y in range(64)}
                screen(qmp, folder, 'inverse', 128, 64, all_pixels - points, **a)
                writer.command(0x3c, 0xa6, 0xa5)
                screen(qmp, folder, 'entire-display-on', 128, 64, all_pixels, **a)
                writer.command(0x3c, 0xa4, 0xae)
                screen(qmp, folder, 'display-off', 128, 64, set(), **a)
                writer.command(0x3c, 0xaf)
                screen(qmp, folder, 'display-on-RAM-retained', 128, 64, points, **a)
                checks += ['segment-and-COM-remap', 'inverse', 'entire-display', 'power-and-RAM-retention']

                qmp.execute('system_reset')
                for _ in range(100):
                    if vm.read(writer.base + 4) == 0:
                        break
                    vm.command('clock_step 1000000')
                need(vm.read(writer.base + 4) == 0, 'Controller reset did not arrive')
                for address in (0x3c, 0x3d):
                    writer.command(address, 0xa1, 0xc8, 0xaf)
                screen(qmp, folder, 'reset-a', 128, 64, set(), **a)
                screen(qmp, folder, 'reset-b', 16, 8, set(), **b)
                checks.append('reset-command-and-GDDRAM-state')
            qmp.execute('quit')
            need(vm.proc.wait(timeout=3) == 0 and vm.eof.wait(3), 'Natural QEMU quit/actual stdout EOF')
            vm.close(expected_exit=True)
        need(not vm.errors, 'SSD process or reader closure failed')
    return {'checks': checks, 'transactions': writer.transactions, 'natural_quit_and_reader_eof': True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--device-module', type=Path)
    parser.add_argument('--machine', choices=('esp32', 'esp32c3'), default='esp32')
    parser.add_argument('--changed', action='store_true')
    args = parser.parse_args()
    qemu, rom, out = args.qemu.resolve(), args.rom_dir.resolve(), args.out.resolve()
    library = args.device_module.resolve() if args.device_module else None
    need(not args.changed or library is not None, 'Changed-DLL marker requires the actual library')
    out.mkdir(parents=True, exist_ok=False)
    inputs = {str(path): digest(path) for path in (qemu, library) if path is not None}
    base = [str(qemu), '-L', str(rom), '-display', 'none', '-serial', 'none', '-monitor', 'none', '-nic', 'none', '-S']
    selection = ['-device-module', 'file=' + str(library).replace(',', ',,')] if library else []
    report = {'passed': False, 'machine': args.machine, 'inputs': inputs, 'cases': []}
    try:
        report['pixels'] = exercise(base + selection, out / 'pixels', args.machine)
        if args.machine == 'esp32c3':
            report['legacy'] = exercise(base + selection, out / 'legacy', args.machine, legacy=True)
        machine = args.machine + (',modular=on' if args.machine == 'esp32' else ',default-peripherals=off')
        for name, prop, marker in [
            ('bad-geometry', 'visible-width=129', b'Invalid SSD1306 panel geometry'),
            ('unknown-property', 'unknown=1', b"Property 'ssd1306.unknown' not found"),
        ]:
            cli(base + selection + ['-M', machine, '-device',
                'ssd1306,id=bad,bus=/i2c0/i2c,address=0x3c,' + prop], out / name, 1, marker)
            report['cases'].append(name)
        if library:
            missing = str(out / 'missing.dll').replace(',', ',,')
            body = cli(base + ['-device-module', 'file=' + missing + ',enabled=off',
                       '-M', 'none', '-device', 'help'], out / 'disabled', 0, b'devices:')
            need(b'name "ssd1306"' not in body, 'Disabled provider supplied an SSD type')
            cli(base + ['-M', machine, '-device', 'ssd1306,bus=/i2c0/i2c,address=0x3c'],
                out / 'missing-provider', 1, b"'ssd1306' is not a valid device model name")
            report['cases'] += ['disabled', 'missing-provider']
        if args.changed:
            cli(base + selection + ['-M', 'none', '-device', 'help'], out / 'changed-description', 0, DESCRIPTION)
            report['cases'].append('fresh-DLL-description')
        report['passed'] = True
    finally:
        report['inputs_unchanged'] = all(digest(Path(path)) == value for path, value in inputs.items())
        report['passed'] &= report['inputs_unchanged']
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    need(report['passed'], 'SSD1306 pixel/protocol checks failed')
    print(json.dumps({'passed': True, 'machine': args.machine, 'builtin': library is None}))


if __name__ == '__main__':
    main()
