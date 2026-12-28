#!/usr/bin/env python3
"""Finite synthetic mouse/LE profile checks on real stopped ESP32 UART2/QMP.

Explicit candidate executable only. No guest firmware, host input or radio.
Run the unchanged keyboard controller separately for its full regression.
"""
import argparse
from contextlib import contextmanager
import json
from pathlib import Path
import socket
import subprocess

from test_bt_keyboard_chardev import Host, QMP, UART, le16, sha
from test_esp32_idf6_compat import StoppedQTest, need

SERVICE = bytes.fromhex('01 00 54 53 45 54 16 9b 3a 4f 2d 7a 00 b1 57 7e')
VALUE = bytes.fromhex('02 00 54 53 45 54 16 9b 3a 4f 2d 7a 00 b1 57 7e')


@contextmanager
def machine(qemu, rom, folder, profile):
    folder.mkdir()
    with socket.socket() as reserve:
        reserve.bind(('127.0.0.1', 0))
        port = reserve.getsockname()[1]
    argv = [str(qemu), '-M', 'esp32', '-accel', 'qtest', '-L', str(rom),
            '-display', 'none', '-monitor', 'none', '-nic', 'none',
            '-global', 'driver=esp_soc.uart,property=fast-rx,value=on',
            '-serial', 'null', '-serial', 'null', '-qtest', 'stdio',
            '-qtest-log', 'none', '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off',
            '-chardev', 'bt-test,id=bt,profile=' + profile, '-serial', 'chardev:bt']
    (folder/'argv.json').write_text(json.dumps(argv, indent=2) + '\n')
    vm, monitor, normal = StoppedQTest(argv, folder), None, False
    try:
        monitor = QMP(port)
        yield ProfileHost(vm, monitor, profile)
        monitor.call('quit')
        need(vm.proc.wait(timeout=4) == 0, 'Natural QMP exit')
        need(vm.eof.wait(2), 'Actual QTest EOF')
        normal = True
    finally:
        if monitor:
            monitor.close()
        vm.close(expected_exit=normal)
        need(not vm.errors, 'QTest controller failure')


class ProfileHost(Host):
    def __init__(self, vm, monitor, profile):
        super().__init__(vm, monitor)
        self.profile = profile
        self.le = profile.startswith('ble-')
        self.peer = bytes([{'keyboard': 1, 'mouse': 2, 'ble-sensor': 3,
                            'ble-data': 4}[profile], 0, 0, 0, 0, 2])

    def quiet(self):
        need(self.vm.read(UART + 0x1c) & 255 == 0, 'Unexpected UART2 output')
        need('fault=0 ' in self.property('status'), 'Unexpected terminal fault')

    def l2cap(self, cid, payload):
        body = le16(len(payload)) + le16(cid) + payload
        need(len(body) <= 128, 'Fixture ACL bound')
        self.send(b'\x02' + le16(1 if self.le else 0x2001) + le16(len(body)) + body)
        self.event(0x13, b'\x01\x01\x00\x01\x00')

    def att(self, request, response):
        self.l2cap(4, request)
        self.acl(4, response)

    def subscribe(self, enable=True):
        self.att(b'\x12\x0c\x00' + le16(enable), b'\x13')

    def connect(self):
        self.complete(0x0c03)
        self.complete(0x0c01, bytes([255]) * 8)
        if self.le:
            # Core7.8.10/11 defaults are usable without Set Scan Parameters.
            self.complete(0x200c, b'\x01\x01')
            ad = b'\x02\x01\x06'
            if self.profile == 'ble-sensor':
                ad += b'\x05\x03\x0f\x18\x1a\x18\x0c\x09QEMU Sensor'
            else:
                ad += b'\x11\x07' + SERVICE + b'\x09\x09QEMUData'
            need(len(ad) <= 31, 'Legacy advertising-data bound')
            self.event(0x3e, b'\x02\x01\x00\x00' + self.peer +
                       bytes([len(ad)]) + ad + b'\xe2')
            self.complete(0x200c, b'\x00\xff')  # Ignored duplicate filter.
            self.quiet()
            self.status(0x200d, b'\x10\x00\x10\x00\x00\x00' + self.peer +
                        b'\x00\x18\x00\x28\x00\x00\x00\xc8\x00\x00\x00\x00\x00')
            self.event(0x3e, b'\x01\x00\x01\x00\x00\x00' + self.peer +
                       b'\x18\x00\x00\x00\xc8\x00\x00')
            need('authenticated=0 encrypted=0 ' in self.property('status'),
                 'Public LE fixture must not mint security state')
        else:
            self.complete(0x0c56, b'\x01')
            self.status(0x0405, self.peer + b'\x18\xcc\x01\x00\x00\x00\x01')
            self.event(3, b'\x00\x01\x00' + self.peer + b'\x01\x00')
            self.status(0x0411, b'\x01\x00')
            self.event(0x31, self.peer)
            self.command(0x042b, self.peer + b'\x01\x00\x03')
            self.event(0x0e, b'\x01\x2b\x04\x00' + self.peer)
            self.event(0x33, self.peer + b'\x40\xe2\x01\x00')
            self.command(0x042c, self.peer)
            self.event(0x0e, b'\x01\x2c\x04\x00' + self.peer)
            self.event(0x36, b'\x00' + self.peer)
            self.event(0x18, self.peer + bytes(16) + b'\x05')
            self.event(6, b'\x00\x01\x00')
            self.status(0x0413, b'\x01\x00\x01')
            self.event(8, b'\x00\x01\x00\x01')

    def begin(self):
        need(self.property('profile') == self.profile, 'CLI selected profile')
        need('synthetic' in self.property('capabilities'), 'Explicit capability boundary')
        self.property('profile', 'unknown', error=True)
        self.property('mouse', '08 00 00', error=True)
        self.property('mouse', '00 80 00', error=True)
        self.property('sensor', '101 0', error=True)
        self.property('sensor', '50 -27316', error=True)
        self.property('data', '00 ' * 20, error=True)
        self.connect()
        self.property('profile', 'keyboard', error=True)

    def finish(self):
        need(self.vm.read(0x3ff4001c) & 255 == 0, 'UART0 console isolation')
        before = self.property('status')
        self.qmp.call('chardev-add', id='aux',
                      backend={'type': 'bt-test', 'data': {'profile': 'ble-data'}})
        self.qmp.call('qom-set', path='/chardevs/aux', property='x-synthetic-data',
                      value='01 02 03')
        self.qmp.call('qom-set', path='/chardevs/aux', property='x-synthetic-reset', value=True)
        need(self.property('status') == before, 'Auxiliary instance isolation')
        self.qmp.call('chardev-remove', id='aux')
        self.qmp.call('chardev-add', error=True, id='invalid',
                      backend={'type': 'bt-test', 'data': {'profile': 'unknown'}})
        need(not any(x['label'] == 'invalid' for x in self.qmp.call('query-chardev')),
             'Failed profile open must not retain backend')
        self.property('disconnect', True)
        self.event(5, b'\x00\x01\x00\x13')
        self.independent_reset()
        need(self.property('profile') == self.profile, 'Reset preserves profile')
        self.quiet()


def mouse(host):
    host.begin()
    host.property('keys', '00 04 00 00 00 00 00', error=True)
    host.channel(0)
    host.channel(1, denied=True)
    host.boot()
    host.channel(1)
    host.property('mouse', '05 81 7f')
    host.acl(0x81, b'\xa1\x02\x05\x81\x7f')
    host.l2cap(0x40, b'\x41\x02')
    host.acl(0x80, b'\xa1\x02\x05\x00\x00')
    host.property('mouse', '00 00 00')
    host.acl(0x81, b'\xa1\x02\x00\x00\x00')
    host.quiet()
    host.finish()
    return {'wirePackets': host.packets, 'bootReportId': 2}


def sensor(host):
    host.begin()
    host.att(b'\x02\xff\x00', b'\x03\x17\x00')
    host.att(b'\x10\x09\x00\x0f\x00\x00\x28',
             b'\x11\x06\x09\x00\x0c\x00\x0f\x18\x0d\x00\x0f\x00\x1a\x18')
    host.att(b'\x0a\x0b\x00', b'\x0b\x64')
    host.att(b'\x0a\x0f\x00', b'\x0b\xd0\x07')
    host.subscribe()
    host.property('sensor', '73 -1234')
    host.acl(4, b'\x1b\x0b\x00\x49')
    host.att(b'\x0a\x0f\x00', b'\x0b\x2e\xfb')
    host.property('sensor', '73 -32768')
    host.quiet()
    host.att(b'\x0a\x0f\x00', b'\x0b\x00\x80')
    host.att(b'\x12\x0b\x00\x32', b'\x01\x12\x0b\x00\x03')
    host.att(b'\x12\x0c\x00\x02\x00', b'\x01\x12\x0c\x00\x13')
    host.subscribe(False)
    host.property('sensor', '50 2000')
    host.quiet()
    host.finish()
    return {'wirePackets': host.packets, 'publicUnencrypted': True}


def data(host):
    host.begin()
    host.att(b'\x10\x09\x00\x0c\x00\x00\x28',
             b'\x11\x14\x09\x00\x0c\x00' + SERVICE)
    host.att(b'\x08\x09\x00\x0c\x00\x03\x28',
             b'\x09\x15\x0a\x00\x1e\x0b\x00' + VALUE)
    host.att(b'\x04\x0b\x00\x0c\x00', b'\x05\x02\x0b\x00' + VALUE)
    host.subscribe()
    value = bytes(range(20))
    host.att(b'\x12\x0b\x00' + value, b'\x13')
    host.acl(4, b'\x1b\x0b\x00' + value)
    host.att(b'\x0a\x0b\x00', b'\x0b' + value)
    host.l2cap(4, b'\x52\x0b\x00\x01\x02\x03')
    host.acl(4, b'\x1b\x0b\x00\x01\x02\x03')
    host.quiet()
    host.property('data', '04 03 02 01')
    host.acl(4, b'\x1b\x0b\x00\x04\x03\x02\x01')
    host.property('data', '')
    host.acl(4, b'\x1b\x0b\x00')
    # Real FIFO backpressure plus bounded notification queue, exact admitted order.
    admitted = []
    for i in range(48):
        try:
            host.property('data', f'{i:02x}')
        except RuntimeError as error:
            need('QMP failure:' in str(error), 'Unexpected admission failure')
            break
        admitted.append(i)
    need(1 <= len(admitted) < 48, 'Finite notification admission')
    need(host.vm.read(UART + 0x1c) & 255 == 128, 'Actual UART FIFO pressure')
    need(' acl_queue=16 ' in host.property('status'), 'Queue full before rejection')
    for i in admitted:
        host.acl(4, b'\x1b\x0b\x00' + bytes([i]))
    host.subscribe(False)
    host.property('data', 'ff')
    host.quiet()
    host.att(b'\x0a\x0b\x00', b'\x0b\xff')
    host.finish()
    return {'wirePackets': host.packets, 'admittedNotifications': len(admitted),
            'publicUnencrypted': True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    exe, rom, out = args.qemu.resolve(), args.rom_dir.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    helpers = [Path(__file__), Path(__file__).with_name('test_bt_keyboard_chardev.py'),
               Path(__file__).with_name('test_esp32_idf6_compat.py')]
    inputs = {str(p): sha(p) for p in [exe, *helpers,
              rom/'esp32-v3-rom.bin', rom/'esp32-v3-rom-app.bin']}
    report = {'passed': False, 'syntheticOnly': True, 'physicalAccess': False,
              'inputs': inputs, 'profiles': {}}
    try:
        for profile, run in [('mouse', mouse), ('ble-sensor', sensor), ('ble-data', data)]:
            with machine(exe, rom, out/profile, profile) as host:
                report['profiles'][profile] = run(host)
        proc = subprocess.run([str(exe), '-M', 'none', '-display', 'none',
                               '-monitor', 'none', '-serial', 'none', '-nic', 'none',
                               '-chardev', 'bt-test,id=invalid,profile=unknown'],
                              capture_output=True, timeout=10)
        (out/'invalid-profile.stderr').write_bytes(proc.stderr)
        need(proc.returncode != 0 and b'Unknown synthetic device profile' in proc.stderr,
             'Unknown CLI profile must fail explicitly')
        report['passed'] = True
    except Exception as error:
        report['failure'] = str(error)
    finally:
        report['inputsUnchanged'] = all(sha(Path(p)) == digest for p, digest in inputs.items())
        report['passed'] &= report['inputsUnchanged']
        (out/'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({'passed': report['passed'], 'failure': report.get('failure')}))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
