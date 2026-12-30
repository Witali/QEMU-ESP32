#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Real direct/socket I2C startup address checks in the qualified Job owner."""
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


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


class Controller:
    def __init__(self, vm, machine, index=0):
        self.vm = vm
        self.base = ((0x3ff53000, 0x3ff67000) if machine == 'esp32' else
                     (0x60013000, 0x60027000))[index]
        self.fifo = (0x6001301c, 0x6002701c)[index]
        c3 = machine == 'esp32c3'
        self.start, self.read, self.stop = ((6, 3, 2) if c3 else (0, 2, 3))
        self.transactions = 0

    def transfer(self, address, payload=b'', count=0):
        need(0 < address < 128 and len(payload) <= 30 and 0 <= count <= 30,
             'Controller fixture bounds')
        need(not (payload and count), 'Separate read/write transaction fixture')
        vm, base = self.vm, self.base
        vm.write(base + 0x18, 3 << 12)
        vm.write(base + 0x18, 0)
        vm.write(base + 0x24, 0xffffffff)
        vm.write(base + 0x28, (1 << 7) | (1 << 10))
        data = bytes([(address << 1) | bool(count)]) + payload
        for value in data:
            vm.write(self.fifo, value)
        need((vm.read(base + 8) >> 18) & 63 == len(data), 'TX FIFO population')
        commands = [self.start << 11, (1 << 11) | (1 << 8) | len(data)]
        if count > 1:
            commands.append((self.read << 11) | (count - 1))
        if count:
            commands.append((self.read << 11) | (1 << 10) | 1)
        commands.append(self.stop << 11)
        for index, command in enumerate(commands):
            vm.write(base + 0x58 + index * 4, command)
        vm.write(base + 4, 0x30)
        need(vm.read(base + 4) == 0x10, 'I2C TRANS_START completion')
        need(vm.read(base + 0x20) == 1 << 7 and vm.read(base + 0x2c) == 1 << 7,
             'I2C ACK/interrupt completion')
        for index, command in enumerate(commands):
            need(vm.read(base + 0x58 + index * 4) == command | (1 << 31),
                 'I2C command completed')
        status = vm.read(base + 8)
        need(status & ((63 << 18) | 16) == 0 and (status >> 8) & 63 == count,
             'I2C bus/FIFO completion')
        result = bytes(vm.read(base + 0x1c) for _ in range(count))
        vm.write(base + 0x24, 0xffffffff)
        need(vm.read(base + 0x20) == vm.read(base + 0x2c) == 0, 'I2C IRQ clear')
        self.transactions += 1
        return result


def machine_options(machine):
    return machine + (',modular=on' if machine == 'esp32' else
                      ',default-peripherals=off')


def device(model, name, *, address=None, bus=0, properties=''):
    result = f'{model},id={name},bus=/i2c{bus}/i2c'
    if address is not None:
        result += f',address={address}'
    if properties:
        result += ',' + properties
    return result


def socket(name, *, address=None, properties=None, model='pcf8575'):
    settings = (f'model={model},gpio=/machine/soc/gpio,scl=22,sda=21,'
                'scl-signal=29,sda-signal=30')
    if properties is not None:
        encoded = json.dumps(properties, separators=(',', ':'))
        settings += ',properties=' + encoded.replace(',', ',,')
    return device('esp-i2c-module', name, address=address, properties=settings)


def positive(command, folder, machine, devices, expected, *, globals_=(),
             wrapped=False):
    folder.mkdir()
    qmp_port = port()
    command += ['-M', machine_options(machine), '-accel', 'qtest',
                '-qtest', 'stdio', '-qtest-log', 'none', '-qmp',
                f'tcp:127.0.0.1:{qmp_port},server=on,wait=off']
    for setting in globals_:
        command += ['-global', setting]
    for setting in devices:
        command += ['-device', setting]
    with closing(Panel(command, folder)) as vm:
        # Establish that the fully configured machine reached actual QTest.
        vm.read(0x3ff4001c if machine == 'esp32' else 0x6000001c)
        with closing(QMP(qmp_port)) as qmp:
            if wrapped:
                need(machine == 'esp32', 'Socket fixture is classic ESP32 only')
                # Enable the existing matrix routes for the fixed wiring.
                for pin, signal in ((22, 29), (21, 30)):
                    vm.write(0x3ff44000 + 0x530 + 4 * pin, signal)
                    vm.write(0x3ff44024, 1 << pin)
            controllers = {}
            for name, model, address, bus in expected:
                path = '/machine/peripheral/' + name
                need(qmp.execute('qom-get', path=path,
                                 property='address') == address,
                     'Effective root address: ' + name)
                if wrapped:
                    need(qmp.execute('qom-get', path=path + '/controller',
                                     property='address') == address,
                         'Socket/endpoint address agreement: ' + name)
                if bus not in controllers:
                    controllers[bus] = Controller(vm, machine, bus)
                controller = controllers[bus]
                if model == 'ssd1306':
                    controller.transfer(address, bytes([0, 0xaf]))
                else:
                    width = 2 if model == 'pcf8575' else 1
                    need(controller.transfer(address, count=width) ==
                         b'\xff' * width,
                         'Initial released input pins: ' + name)
                    value = bytes((address ^ (0x55 + index)) & 255
                                  for index in range(width))
                    controller.transfer(address, value)
                    need(controller.transfer(address, count=width) == value,
                         'Addressed PCF output/readback: ' + name)
                    controller.transfer(address, b'\xff' * width)
                    # Released output bits allow external input sampling.
                    endpoint = path + '/controller' if wrapped else path
                    vm.command(f'set_irq_in {endpoint} unnamed-gpio-in 0 0')
                    need(controller.transfer(address, count=width) ==
                         b'\xfe' + b'\xff' * (width - 1),
                         'External input sample: ' + name)
                    vm.command(f'set_irq_in {endpoint} unnamed-gpio-in 0 1')
                    need(controller.transfer(address, count=width) ==
                         b'\xff' * width,
                         'External input release: ' + name)
            qmp.execute('quit')
            need(vm.proc.wait(timeout=3) == 0 and vm.eof.wait(3),
                 'Natural QEMU quit/EOF')
            vm.close(expected_exit=True)
        need(not vm.errors, 'Process/QTest reader closure')
    return {'instances': len(expected),
            'transactions': sum(c.transactions for c in controllers.values()),
            'natural_quit_and_reader_eof': True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--device-module', type=Path, action='append',
                        default=[])
    parser.add_argument('--machine', choices=('esp32', 'esp32c3'),
                        default='esp32')
    args = parser.parse_args()
    qemu, rom = args.qemu.resolve(), args.rom_dir.resolve()
    out = args.out.resolve()
    libraries = [p.resolve() for p in args.device_module]
    inputs = {str(path): digest(path) for path in [qemu] + libraries}
    out.mkdir(parents=True, exist_ok=False)
    command = [str(qemu), '-L', str(rom), '-display', 'none', '-serial', 'none',
               '-monitor', 'none', '-nic', 'none', '-S']
    for library in libraries:
        command += ['-device-module', 'file=' + str(library).replace(',', ',,')]
    report = {'passed': False, 'machine': args.machine, 'inputs': inputs,
              'positive': {}, 'negative': []}
    try:
        # Valid direct baselines precede every intended CLI failure.
        for tag, model, variant, base in [
            ('pcf74', 'pcf8574', 'pcf8574', 0x20),
            ('pcf74a', 'pcf8574', 'pcf8574a', 0x38),
            ('pcf75', 'pcf8575', None, 0x20),
        ]:
            devices, expected = [], []
            for bits in range(8):
                settings = ','.join(
                    f'a{bit}={"on" if bits & (1 << bit) else "off"}'
                    for bit in range(3))
                if variant:
                    settings += ',variant=' + variant
                devices.append(device(model, f'p{bits}', properties=settings))
                expected.append((f'p{bits}', model, base | bits, 0))
            report['positive'][tag] = positive(
                command.copy(), out / tag, args.machine, devices, expected)
        oleds = [device('ssd1306', 'a', properties='sa0=off,magnify=1'),
                 device('ssd1306', 'b', properties='sa0=on,magnify=1')]
        report['positive']['ssd'] = positive(
            command.copy(), out / 'ssd', args.machine, oleds,
            [('a', 'ssd1306', 0x3c, 0), ('b', 'ssd1306', 0x3d, 0)])
        defaults = [device('pcf8575', 'a'),
                    device('pcf8574', 'b', address=0x3f),
                    device('ssd1306', 'c', properties='magnify=1')]
        report['positive']['defaults'] = positive(
            command.copy(), out / 'defaults', args.machine, defaults,
            [('a', 'pcf8575', 0x20, 0), ('b', 'pcf8574', 0x3f, 0),
             ('c', 'ssd1306', 0x3c, 0)])
        if args.machine != 'esp32c3':
            report['positive']['separate-buses'] = positive(
                command.copy(), out / 'separate-buses', args.machine,
                [device('pcf8575', 'a', address=0x20),
                 device('pcf8574', 'b', address=0x20, bus=1)],
                [('a', 'pcf8575', 0x20, 0), ('b', 'pcf8574', 0x20, 1)])
        if args.machine == 'esp32':
            for tag, devices, expected, globals_ in [
                ('socket-straps', [socket('a', properties={'a0': 'on'})],
                 [('a', 'pcf8575', 0x21, 0)], []),
                ('socket-agreement', [socket('a', address=0x22,
                                            properties={'address': 0x22,
                                                        'a1': 'on'})],
                 [('a', 'pcf8575', 0x22, 0)], []),
                ('socket-global', [socket('a', address=0x23)],
                 [('a', 'pcf8575', 0x23, 0)],
                 ['pcf8575.address=0x22']),
            ]:
                report['positive'][tag] = positive(
                    command.copy(), out / tag, args.machine, devices, expected,
                    globals_=globals_, wrapped=True)
        failures = []
        for model in ('pcf8574', 'pcf8575', 'ssd1306'):
            for value in (0, 0x1f, 0x40, 0x7f):
                failures.append((f'{model}-range-{value}',
                                 [device(model, 'bad', address=value)],
                                 b'outside the permitted'))
        failures += [
            ('strap-conflict', [device('pcf8575', 'bad', address=0x20,
                                       properties='a0=on')],
             b'conflicts with address'),
            ('variant-conflict', [device('pcf8574', 'bad', address=0x38,
                                         properties='variant=pcf8574')],
             b'outside the permitted'),
            ('sa0-conflict', [device('ssd1306', 'bad', address=0x3c,
                                     properties='sa0=on')],
             b'conflicts with address'),
            ('bad-strap', [device('pcf8575', 'bad', properties='a0=invalid')],
             b"Parameter 'a0' does not accept value 'invalid'"),
        ]
        for first, second in [('pcf8574', 'pcf8575'), ('pcf8575', 'pcf8574'),
                              ('ssd1306', 'pcf8574'), ('pcf8574', 'ssd1306')]:
            address = 0x3c if 'ssd1306' in (first, second) else 0x20
            failures.append((first + '-duplicate-' + second,
                             [device(first, 'a', address=address),
                              device(second, 'b', address=address)],
                             b'already used'))
        if args.machine == 'esp32':
            failures += [
                ('socket-address-conflict', [socket('bad', address=0x20,
                                                   properties={
                                                       'address': 0x21})],
                 b'conflicts with outer address'),
                ('socket-range', [socket('bad', address=0x40)],
                 b'outside the permitted'),
                ('socket-duplicate', [device('pcf8574', 'a', address=0x20),
                                      socket('bad')], b'already used'),
                ('socket-recursion', [socket('bad', model='esp-i2c-module')],
                 b'physical I2C endpoint'),
            ]
        for tag, devices, marker in failures:
            candidate = command + ['-M', machine_options(args.machine)]
            for setting in devices:
                candidate += ['-device', setting]
            cli(candidate, out / tag, 1, marker)
            report['negative'].append(tag)
        report['passed'] = True
    finally:
        report['inputs_unchanged'] = all(
            digest(Path(path)) == value for path, value in inputs.items())
        report['passed'] &= report['inputs_unchanged']
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    need(report['passed'], 'I2C startup address tests failed')
    print(json.dumps({'passed': True, 'machine': args.machine,
                      'negative_cases': len(failures)}))


if __name__ == '__main__':
    main()
