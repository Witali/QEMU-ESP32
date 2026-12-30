#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Fixed startup/instance controls for the real PCF DLL, inside an owned Job."""
import argparse
from contextlib import closing
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_esp32_cyd_panel import Panel
from test_esp32_idf6_compat import need
from test_esp32_keyboard_uart import QMP
from test_esp32_pcf8574 import Master
from test_esp_modules import port

DESCRIPTION = b'PCF8575 16-bit I2C GPIO expander'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def cli(command, folder, expected, marker):
    folder.mkdir()
    with (folder / 'stdout.log').open('xb') as out, (folder / 'stderr.log').open('xb') as err:
        process = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=out, stderr=err,
                                   creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            deadline = time.monotonic() + 10
            while process.poll() is None:
                need(time.monotonic() < deadline, 'CLI control deadline')
                need((folder / 'stdout.log').stat().st_size <= 1048576 and
                     (folder / 'stderr.log').stat().st_size <= 1048576, 'CLI output bound')
                time.sleep(.02)
            terminal = process.wait(timeout=2)
            (folder / 'terminal.json').write_text(
                json.dumps({'actual': terminal, 'expected': expected}) + '\n')
            need(terminal == expected, 'CLI control exit status')
            need((folder / 'stdout.log').stat().st_size <= 1048576 and
                 (folder / 'stderr.log').stat().st_size <= 1048576, 'Final CLI output bound')
        except BaseException:
            if process.poll() is None:
                process.kill()
                process.wait(timeout=2)
            raise
    body = (folder / 'stdout.log').read_bytes() + (folder / 'stderr.log').read_bytes()
    need(marker in body, 'CLI control diagnostic or model description missing')
    return body


def instances(command, folder):
    folder.mkdir()
    devices = [('pcf8574', 'a', 0x20), ('pcf8574', 'b', 0x3f),
               ('pcf8575', 'c', 0x21), ('pcf8575', 'd', 0x27)]
    for model, name, address in devices:
        command += ['-device', f'{model},id={name},bus=/i2c0/i2c,address={address}']
    qmp_port = port()
    command += ['-M', 'esp32,modular=on', '-accel', 'qtest', '-qtest', 'stdio',
                '-qtest-log', 'none', '-qmp', f'tcp:127.0.0.1:{qmp_port},server=on,wait=off']
    with closing(Panel(command, folder)) as vm:
        vm.read(0x3ff4001c)
        with closing(QMP(qmp_port)) as qmp:
            a, b, c, d = [Master(vm, address) for _, _, address in devices]
            for bus in (a, b):
                bus.expect(0xff)
            for bus in (c, d):
                bus.expect_bytes(b'\xff\xff')
            a.write(0x55)
            a.expect(0x55)
            b.expect(0xff)
            c.write(0x12, 0x34, 0x56)
            c.expect_bytes(b'\x12\x34')
            d.expect_bytes(b'\xff\xff')
            b.write(0xaa)
            a.expect(0x55)
            b.expect(0xaa)
            c.expect_bytes(b'\x12')
            c.expect_bytes(b'\x12\x34')
            d.write(0x80, 0x01)
            c.expect_bytes(b'\x12\x34')
            d.expect_bytes(b'\x80\x01')

            # Characterize the existing PCF8574 active-low interrupt contract.
            a.write(0xff)
            a.expect(0xff)
            path = '/machine/peripheral/a'
            vm.command(f'irq_intercept_out {path} nINT')
            with (folder / 'qtest-received.bin').open('rb') as trace:
                trace.read()
                vm.command(f'set_irq_in {path} unnamed-gpio-in 0 0')
                a.expect(0xfe)
                vm.command(f'set_irq_in {path} unnamed-gpio-in 0 1')
                a.expect(0xff)
                a.write(0)
                a.expect(0)
                edges = [line.split()[1:] for line in trace.read().splitlines()
                         if line.startswith(b'IRQ ')]
                need(edges == [[b'raise', b'0'], [b'lower', b'0'], [b'raise', b'0'],
                               [b'lower', b'0'], [b'raise', b'0']], 'PCF8574 nINT edges')
            b.expect(0xaa)
            c.expect_bytes(b'\x12\x34')
            d.expect_bytes(b'\x80\x01')
            qmp.execute('system_reset')
            for _ in range(100):
                if vm.read(a.base + 4) == 0:
                    break
                vm.command('clock_step 1000000')
            need(vm.read(a.base + 4) == 0, 'System reset did not arrive')
            a.expect(0xff)
            b.expect(0xff)
            c.expect_bytes(b'\xff\xff')
            d.expect_bytes(b'\xff\xff')
            qmp.execute('quit')
            need(vm.proc.wait(timeout=3) == 0, 'Natural QEMU quit failed')
            need(vm.eof.wait(3), 'Actual QTest stdout EOF missing')
            vm.close(expected_exit=True)
        need(not vm.errors, 'QTest process or reader closure failed')
    return {'instances': 4, 'partial_pairs': True, 'isolated_latches': True,
            'nint_edges': 5, 'reset': True, 'natural_quit_and_reader_eof': True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'library', 'out'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--changed', action='store_true')
    args = parser.parse_args()
    qemu, library = args.qemu.resolve(), args.library.resolve()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    inputs = {str(path): digest(path) for path in (qemu, library)}
    base = [str(qemu), '-L', str(args.rom_dir.resolve()), '-display', 'none',
            '-serial', 'none', '-monitor', 'none', '-nic', 'none', '-S']
    selection = ['-device-module', 'file=' + str(library).replace(',', ',,')]
    report = {'passed': False, 'inputs': inputs, 'cases': []}
    try:
        # Establish the real machine/ROM/bus/provider baseline before fault controls.
        report['instances'] = instances(base + selection, out / 'instances')
        if args.changed:
            cli(base + selection + ['-M', 'none', '-device', 'help'], out / 'changed-description',
                0, DESCRIPTION)
            report['cases'].append('fresh-DLL-description')
        else:
            missing = str(out / 'missing.dll').replace(',', ',,')
            body = cli(base + ['-device-module', 'file=' + missing + ',enabled=off',
                              '-M', 'none', '-device', 'help'], out / 'disabled', 0, b'devices:')
            need(b'name "pcf8574"' not in body and b'name "pcf8575"' not in body,
                 'Disabled selection supplied a PCF type')
            failures = [
                ('missing', ['-device-module', 'file=' + missing], b'Cannot load device module'),
                ('relative', ['-device-module', 'file=relative.dll'], b'absolute drive or UNC path'),
                ('duplicate-module', selection + selection, b'selected more than once'),
                ('unknown-module-setting', selection[:-1] + [selection[-1] + ',unknown=1'], b'Invalid parameter'),
            ]
            for name, options, marker in failures:
                cli(base + options + ['-M', 'none', '-device', 'help'], out / name, 1, marker)
                report['cases'].append(name)
            for name, devices, marker in [
                ('missing-provider', [], b"'pcf8574' is not a valid device model name"),
                ('bad-property', selection, b"Property 'pcf8574.unknown' not found"),
            ]:
                model = ('pcf8574,id=missing,bus=/i2c0/i2c,address=0x20'
                         if name == 'missing-provider' else
                         'pcf8574,id=bad,bus=/i2c0/i2c,address=0x20,unknown=1')
                cli(base + devices + ['-M', 'esp32,modular=on', '-device', model],
                    out / name, 1, marker)
                report['cases'].append(name)
        report['passed'] = True
    finally:
        report['inputs_unchanged'] = all(digest(Path(path)) == value for path, value in inputs.items())
        report['passed'] &= report['inputs_unchanged']
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    need(report['passed'], 'PCF acceptance failed')
    print(json.dumps({'passed': True, 'changed': args.changed, 'instances': 4}))


if __name__ == '__main__':
    main()
