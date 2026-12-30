#!/usr/bin/env python3
"""Exercise the PCF8575 on ESP32 I2C0 using QTest and headless QMP."""

import argparse
from contextlib import closing
import json
from pathlib import Path
import subprocess
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_esp32_cyd_panel import Panel
from test_esp32_idf6_compat import need
from test_esp32_keyboard_uart import QMP
from test_esp32_pcf8574 import (
    CHECK_ACK, COMPLETE, END, END_DETECT, LAST_NACK, Master, READ, START,
    STOP, WRITE, check_controls, digest, key,
)
from test_esp_modules import port


class ButtonQMP(QMP):
    device = 'pcf8575-buttons'


class PairedMaster(Master):
    ports = 2

    def expect(self, value, count=1, *, high=0xff):
        self.expect_bytes(bytes([value, high]) * count)


def check_pairs(bus, qmp, case):
    address = bus.address
    case['stage'] = 'I2C0 addresses'
    bus.probe(0x48, True)  # TMP105
    for candidate in range(0x20, 0x28):
        bus.probe(candidate, candidate == address)
    bus.probe(0x38, False)
    Master(bus.vm, address, 1).probe(address, False)
    case['stage'] = 'paired writes and reads'
    bus.expect(0xff)
    bus.write(0x5a, 0xc3)
    bus.expect(0x5a, 3, high=0xc3)
    bus.write(0x00)  # STOP discards this incomplete pair.
    bus.expect(0x5a, high=0xc3)
    bus.write(0, 0, 0x12, 0x34, 0x56)
    bus.expect(0x12, high=0x34)
    bus.expect_bytes(b'\x12')  # Next read must restart at port 0.
    bus.expect(0x12, high=0x34)

    case['stage'] = 'write split over END and repeated START'
    bus.begin(address << 1, 0x81)
    bus.phase([START, WRITE | CHECK_ACK | 2, END], END_DETECT)
    bus.begin(0x42, (address << 1) | 1)
    data = bus.phase([WRITE | CHECK_ACK | 1, START, WRITE | CHECK_ACK | 1,
                      READ | 1, READ | LAST_NACK | 1, STOP], COMPLETE, 2)
    need(data == b'\x81\x42', 'split pair across END')
    bus.begin(address << 1, 0xff, (address << 1) | 1)
    data = bus.phase([START, WRITE | CHECK_ACK | 2, START, WRITE | CHECK_ACK | 1,
                      READ | 3, READ | LAST_NACK | 1, STOP], COMPLETE, 4)
    need(data == b'\x81\x42' * 2, 'incomplete pair before repeated START')

    case['stage'] = 'active-low switch and output latch'
    key(qmp, 'up', True)
    bus.expect(0x80, high=0x42)
    bus.write(0xfe, 0x7f)
    key(qmp, 'up', False)
    bus.expect(0xfe, high=0x7f)
    bus.write(0xff, 0xff)
    bus.expect(0xff)


def check_gpio(vm, case):
    """Observe every output and sink each released pin on a standalone part."""
    path = '/machine/peripheral/pcf-output'
    bus = PairedMaster(vm, 0x20)
    bus.write(0, 0)
    vm.command(f'irq_intercept_out {path}')
    with (vm.folder / 'qtest-received.bin').open('rb') as stream:
        def edges():
            return [line.split()[1:] for line in stream.read().splitlines()
                    if line.startswith(b'IRQ ')]

        for pin in range(16):
            case['stage'] = f'GPIO {pin}'
            lo, hi = (1 << pin).to_bytes(2, 'little')
            bus.begin(0x40, lo)
            bus.phase([START, WRITE | CHECK_ACK | 2, END], END_DETECT)
            need(not edges(), 'output changed before second byte')
            bus.begin(hi)
            bus.phase([WRITE | CHECK_ACK | 1, STOP], COMPLETE)
            bus.expect(lo, high=hi)
            number = str(pin).encode()
            need(edges() == [[b'raise', number]], 'output did not rise')
            vm.command(f'set_irq_in {path} unnamed-gpio-in {pin} 0')
            bus.expect(0, high=0)
            need(edges() == [[b'lower', number]], 'external sink did not win')
            bus.write(0, 0)
            vm.command(f'set_irq_in {path} unnamed-gpio-in {pin} 1')
            bus.expect(0, high=0)
            need(not edges(), 'sink release overrode low latch')
    case['output_pins'] = 16
    case['i2c0_phases'] = bus.phases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for flag in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + flag, type=Path, required=True)
    parser.add_argument('--device-module', type=Path)
    args = parser.parse_args()
    qemu, rom, out = args.qemu.resolve(), args.rom_dir.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    base = [str(qemu), '-L', str(rom), '-accel', 'qtest', '-display', 'none',
            '-serial', 'none', '-monitor', 'none', '-nic', 'none', '-qtest', 'stdio',
            '-qtest-log', 'none', '-M']
    library = args.device_module.resolve() if args.device_module else None
    if library:
        base[1:1] = ['-device-module', 'file=' + str(library).replace(',', ',,')]
    sources = ('hw/gpio/pcf8575.c', 'include/hw/gpio/pcf8575.h',
               'hw/gpio/Kconfig', 'hw/gpio/meson.build', 'hw/xtensa/Kconfig',
               'hw/xtensa/esp32.c', 'hw/input/esp32_buttons.c', 'hw/i2c/esp32_i2c.c',
               'hw/i2c/core.c', 'tools/test_esp32_pcf8574.py', 'tools/test_esp32_pcf8575.py',
               'tools/test_esp32_cyd_panel.py', 'tools/test_esp32_idf6_compat.py',
               'tools/test_esp32_keyboard_uart.py', 'tools/test_esp_modules.py')
    root = Path(__file__).resolve().parents[1]
    report = {'passed': False, 'qemu_sha256': digest(qemu),
              'source_sha256': {p: digest(root / p) for p in sources}, 'cases': []}
    if library:
        report['device_module_sha256'] = digest(library)
    try:
        enabled = 'esp32,st7789=on,pcf8575-buttons=on'
        bad = [('esp32,pcf8575-buttons=on', b'pcf8575-buttons requires'),
               (enabled + ',modular=on', b'pcf8575-buttons requires'),
               (enabled + ',pcf8574-buttons=on,pcf8574-addr=0x38', b'mutually exclusive')]
        bad += [(enabled + f',pcf8575-addr={addr:#x}', b'pcf8575-addr must be')
                for addr in (0x1f, 0x28, 0x38, 0x3f, 0x40)]
        for machine, error in bad:
            result = subprocess.run(base + [machine], input=b'', capture_output=True, timeout=5)
            need(result.returncode != 0 and error in result.stderr, f'wrong result for {machine}')
            report['cases'].append({'machine': machine, 'stage': 'reject', 'passed': True})

        machine = 'esp32,st7789=on,pcf8575-addr=0x27'
        folder = out / 'address-only'
        folder.mkdir()
        with closing(Panel(base + [machine], folder)) as vm:
            bus = Master(vm, 0x27)
            bus.probe(0x20, False)
            bus.probe(0x27, False)
        need(not vm.errors, 'address-only fixture cleanup failure')
        report['cases'].append({'machine': machine, 'stage': 'disabled', 'passed': True})

        for addr in range(0x20, 0x28):
            mode, machine = 'legacy', enabled
            if addr == 0x26:
                mode, machine = 'ili9341', 'esp32,ili9341=on,pcf8575-buttons=on'
            elif addr == 0x27:
                mode, machine = 'square', enabled + ',st7789-square=on'
            if addr != 0x20:
                machine += f',pcf8575-addr={addr:#x},pcf8574-addr=0x38'
            case = {'machine': machine, 'stage': 'launch'}
            report['cases'].append(case)
            folder = out / f'{mode}-{addr}'
            folder.mkdir()
            p = port()
            command = base + [machine, '-qmp', f'tcp:127.0.0.1:{p},server=on,wait=off']
            with closing(Panel(command, folder)) as vm:
                bus = PairedMaster(vm, addr)
                bus.probe(addr, True)
                with closing(ButtonQMP(p)) as qmp:
                    need(qmp.execute('qom-get', path='/machine', property='pcf8575-addr')
                         == addr, 'PCF8575 address readback')
                    need(qmp.execute('qom-get', path='/machine', property='pcf8574-addr')
                         == (0x20 if addr == 0x20 else 0x38), 'PCF8574 address readback')
                    check_pairs(bus, qmp, case)
                    check_controls(bus, qmp, mode, case)
            need(not vm.errors, 'button fixture cleanup failure')
            case['passed'] = True

        device = 'pcf8575,id=pcf-output,bus=/i2c0/i2c,address=0x20'
        case = {'machine': 'esp32,modular=on', 'device': device, 'stage': 'launch'}
        report['cases'].append(case)
        folder = out / 'outputs'
        folder.mkdir()
        with closing(Panel(base + [case['machine'], '-device', device], folder)) as vm:
            check_gpio(vm, case)
        need(not vm.errors, 'output fixture cleanup failure')
        case['passed'] = True
        report['passed'] = True
    finally:
        report['unchanged'] = report['qemu_sha256'] == digest(qemu)
        if library:
            report['unchanged'] &= report['device_module_sha256'] == digest(library)
        report['passed'] &= report['unchanged']
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    need(report['passed'], 'executable changed')
    print('PASS', len(report['cases']), 'PCF8575 configurations')


if __name__ == '__main__':
    main()
