#!/usr/bin/env python3
"""Check actual ST7789 QMP keyboard bytes in UART0 without guest firmware."""
import argparse
import hashlib
import json
from pathlib import Path
import socket
import sys

sys.dont_write_bytecode = True
from test_esp32_idf6_compat import StoppedQTest, need


class QMP:
    def __init__(self, port):
        self.socket = socket.create_connection(('127.0.0.1', port), timeout=3)
        self.stream = self.socket.makefile('rwb')
        self.stream.readline()
        self.execute('qmp_capabilities')

    def execute(self, name, **arguments):
        self.stream.write((json.dumps({'execute': name, 'arguments': arguments}) + '\n').encode())
        self.stream.flush()
        while True:
            reply = json.loads(self.stream.readline())
            need('error' not in reply, 'QMP command failed: ' + str(reply.get('error')))
            if 'return' in reply:
                return reply['return']

    def close(self):
        self.stream.close()
        self.socket.close()


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + option, type=Path, required=True)
    args = parser.parse_args()
    qemu, rom, out = args.qemu.resolve(), args.rom_dir.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    flash = out / 'synthetic-flash.bin'
    flash.write_bytes(b'\xff' * (4 * 1024 * 1024))
    before = digest(qemu), digest(flash)
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        port = listener.getsockname()[1]
    command = [str(qemu), '-M', 'esp32,st7789=on', '-accel', 'qtest', '-L', str(rom),
               '-drive', f'file={flash},if=mtd,format=raw,snapshot=on',
               '-display', 'none', '-serial', 'none', '-monitor', 'none', '-nic', 'none',
               '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off',
               '-qtest', 'stdio', '-qtest-log', 'none']
    vm = StoppedQTest(command, out)
    qmp = None
    results = []
    try:
        need(vm.read(0x3ff4001c) & 255 == 0, 'UART starts empty')
        qmp = QMP(port)
        for key, expected in [('down', b'\x1b[B'), ('s', b's'), ('up', b'\x1b[A'),
                              ('w', b'w'), ('right', b'\x1b[C'), ('d', b'd'),
                              ('left', b'\x1b[D'), ('a', b'a'), ('ret', b'\r'),
                              ('esc', b'\x1b\x1b')]:
            qmp.execute('send-key', keys=[{'type': 'qcode', 'data': key}], **{'hold-time': 80})
            for _ in range(200):
                if vm.read(0x3ff4001c) & 255:
                    break
                vm.command('clock_step 1000000')
            count = vm.read(0x3ff4001c) & 255
            actual = bytes(vm.read(0x3ff40000) & 255 for _ in range(count))
            for _ in range(100):
                vm.command('clock_step 1000000')
            release_count = vm.read(0x3ff4001c) & 255
            results.append({'key': key, 'expected_hex': expected.hex(), 'actual_hex': actual.hex(),
                            'release_bytes': release_count,
                            'passed': actual == expected and release_count == 0})
    finally:
        if qmp:
            qmp.close()
        vm.close()
    report = {'qemu_sha256': before[0], 'cases': results,
              'inputs_unchanged': before == (digest(qemu), digest(flash)),
              'controller_errors': vm.errors, 'test_sha256': digest(Path(__file__))}
    report['passed'] = all(r['passed'] for r in results) and report['inputs_unchanged'] and not vm.errors
    (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
