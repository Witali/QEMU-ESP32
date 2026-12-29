#!/usr/bin/env python3
"""Bounded generic HID-controls wire proof over real ESP32 UART2/QMP.

This stops the CPUs and tests the synthetic controller. It is separate from
the normal-ROM genuine NimBLE-to-LCD firmware witness.
"""
import argparse
from contextlib import contextmanager
import json
from pathlib import Path
import socket
import uuid

from test_bt_hids_chardev import AggregateQTest, HidsHost, REPORT_MAP, flow_setup
from test_bt_keyboard_chardev import Host, QMP, le16, sha
from test_esp32_idf6_compat import need

PEER = bytes([6, 0, 0, 0, 0, 2])
MAP = REPORT_MAP + bytes.fromhex(
    '05 0c 09 01 a1 01 85 02 15 00 26 ff 03 19 00 2a ff 03 '
    '75 10 95 01 81 00 c0 '
    '05 01 09 80 a1 01 85 03 15 00 25 01 19 81 29 83 '
    '75 01 95 03 81 02 75 05 95 01 81 01 c0')
CONSUMER = (0xe9, 0xea, 0xe2, 0xb6, 0xb5, 0xb7, 0xb0, 0xcd,
            0x221, 0x223, 0x196, 0x18a)


class ControlsHost(HidsHost):
    def __init__(self, vm, monitor):
        Host.__init__(self, vm, monitor)
        self.profile, self.peer, self.le = 'ble-hid-controls', PEER, True

    def connect(self, scenario='confirm', flow_before_size=False):
        self.complete(0x0c03)
        self.complete(0x0c01, bytes([255]) * 8)
        if flow_before_size:
            self.complete(0x0c31, b'\x01')
        self.command(0x1002)
        supported = self.packet()
        need(len(supported) == 71 and supported[:7] == b'\x04\x0e\x44\x01\x02\x10\x00'
             and supported[9] & 0x80 and supported[34] & 0x80 and supported[35] & 1,
             'Declared HIDS remote-version/Rand/encryption subset')
        self.command(0x2018)
        random = self.packet()
        need(len(random) == 15 and random[:7] == b'\x04\x0e\x0c\x01\x18\x20\x00',
             'Established production entropy field; no sample/quality logging')
        self.property('scenario', scenario)
        self.complete(0x200c, b'\x01\x01')
        ad = bytes.fromhex('02 01 06 07 03 12 18 0f 18 0a 18 03 19 c0 03')
        ad += b'\x0e\x09QEMU HID Ctrl'
        need(len(ad) == 30, 'Generic HID legacy advertising size')
        self.event(0x3e, b'\x02\x01\x00\x00' + PEER + bytes([len(ad)]) + ad + b'\xe2')
        self.complete(0x200c, b'\x00\xff')
        self.status(0x200d, b'\x10\x00\x10\x00\x00\x00' + PEER +
                    b'\x00\x18\x00\x28\x00\x00\x00\xc8\x00\x00\x00\x00\x00')
        self.event(0x3e, b'\x01\x00\x01\x00\x00\x00' + PEER +
                   b'\x18\x00\x00\x00\xc8\x00\x00')
        self.status(0x2016, b'\x01\x00')
        self.event(0x3e, b'\x04\x00\x01\x00\x01' + bytes(7))
        self.status(0x041d, b'\x01\x00')
        self.event(0x0c, b'\x00\x01\x00\x06\xff\xff\x02\x00')


@contextmanager
def machine(qemu, rom, folder):
    folder.mkdir()
    name = 'hid-controls-' + uuid.uuid4().hex
    with socket.socket() as reserve:
        reserve.bind(('127.0.0.1', 0))
        port = reserve.getsockname()[1]
    argv = [str(qemu), '-name', name, '-M', 'esp32,audiodev=quiet',
            '-audiodev', 'none,id=quiet', '-accel', 'qtest', '-L', str(rom),
            '-display', 'none', '-monitor', 'none', '-nic', 'none',
            '-global', 'driver=esp_soc.uart,property=fast-rx,value=on',
            '-serial', 'null', '-serial', 'null', '-qtest', 'stdio',
            '-qtest-log', 'none', '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off',
            '-chardev', 'bt-test,id=bt,profile=ble-hid-controls', '-serial', 'chardev:bt']
    (folder/'argv.json').write_text(json.dumps(argv, indent=2)+'\n')
    vm, monitor, normal = AggregateQTest(argv, folder), None, False
    try:
        monitor = QMP(port)
        need(monitor.call('query-name').get('name') == name, 'Owned controls monitor identity')
        yield ControlsHost(vm, monitor)
        monitor.call('quit')
        need(vm.proc.wait(timeout=4) == 0, 'Natural controls QMP exit')
        need(vm.eof.wait(2), 'Actual controls QTest EOF')
        normal = True
    finally:
        if monitor:
            monitor.close()
        vm.close(expected_exit=normal)
        need(not vm.errors, 'Controls QTest reader failure')


def positive(host):
    need(host.property('profile') == 'ble-hid-controls', 'Opt-in profile selected')
    need(host.property('status').startswith('synthetic-v4 '), 'Explicit fixture boundary')
    host.property('consumer', 'e9 00', error=True)
    host.property('system', '01', error=True)
    host.connect()
    host.att(b'\x0a\x15\x00', b'\x01\x0a\x15\x00\x0f')
    host.encrypt()
    host.att(b'\x02\x00\x01', b'\x03\x17\x00')
    for offset in range(0, len(MAP), 22):
        request = b'\x0a\x15\x00' if not offset else b'\x0c\x15\x00'+le16(offset)
        host.att(request, bytes([0x0b if not offset else 0x0d])+MAP[offset:offset+22])
    host.att(b'\x0c\x15\x00'+le16(len(MAP)), b'\x0d')
    host.att(b'\x0c\x15\x00'+le16(len(MAP)+1), b'\x01\x0c\x15\x00\x07')
    for handle, report_id, report_type in [(27,1,1), (30,1,2), (34,2,1), (38,3,1)]:
        host.att(b'\x0a'+le16(handle), bytes([0x0b, report_id, report_type]))
    for characteristic in (0x2a4e, 0x2a22, 0x2a32):
        host.att(b'\x08\x01\x00\xff\xff'+le16(characteristic), b'\x01\x08\x01\x00\x0a')
    host.property('consumer', 'e9 00', error=True)
    host.att(b'\x12\x21\x00\x01\x00', b'\x13')
    host.property('system', '01', error=True)
    for selector in CONSUMER:
        value = le16(selector)
        host.property('consumer', value.hex(' '))
        host.acl(4, b'\x1b\x20\x00'+value)
        host.att(b'\x0a\x20\x00', b'\x0b'+value)
        host.property('consumer', '00 00')
        host.acl(4, b'\x1b\x20\x00\x00\x00')
    host.att(b'\x12\x25\x00\x01\x00', b'\x13')
    for mask in (1, 2, 4, 7):
        host.property('system', f'{mask:02x}')
        host.acl(4, b'\x1b\x24\x00'+bytes([mask]))
        host.property('system', '00')
        host.acl(4, b'\x1b\x24\x00\x00')
    host.att(b'\x12\x1a\x00\x01\x00', b'\x13')
    host.property('keys', '02 04 00 00 00 00 00')
    host.acl(4, b'\x1b\x19\x00\x02\x00\x04'+bytes(5))
    for control, invalid in [('consumer','00 04'), ('consumer','e9'),
                             ('consumer','zz 00'), ('system','08'), ('system','01 00')]:
        host.property(control, invalid, error=True)
    host.quiet()
    host.l2cap(4, b'\x52\x17\x00\x00')
    host.property('consumer', 'e9 00', error=True)
    host.property('system', '01', error=True)
    host.quiet()
    host.l2cap(4, b'\x52\x17\x00\x01')
    host.att(b'\x12\x21\x00\x00\x00', b'\x13')
    host.property('consumer', 'e9 00', error=True)
    host.property('system', '01')
    host.acl(4, b'\x1b\x24\x00\x01')
    host.finish()
    host.property('consumer', '00 00', error=True)
    host.property('system', '00', error=True)
    return {'wirePackets': host.packets, 'mapBytes': len(MAP),
            'consumerPressReleasePairs': len(CONSUMER), 'systemPressReleasePairs': 4,
            'independentSubscriptions': True, 'reportOnly': True}


def rejected(host):
    host.connect('reject-encryption')
    host.encrypt(status=5)
    host.event(5, b'\x00\x01\x00\x05')
    host.property('consumer', 'e9 00', error=True)
    host.property('system', '01', error=True)
    host.quiet()
    host.independent_reset()
    host.quiet()
    return {'wirePackets': host.packets, 'acceptedReports': 0}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--'+name, type=Path, required=True)
    args = parser.parse_args()
    exe, rom, out = args.qemu.resolve(), args.rom_dir.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    helpers = [Path(__file__), *[Path(__file__).with_name(n) for n in
        ('test_bt_hids_chardev.py', 'test_bt_keyboard_chardev.py',
         'test_bt_profiles_chardev.py', 'test_esp32_idf6_compat.py')]]
    inputs = {str(p): sha(p) for p in [exe, *helpers,
              rom/'esp32-v3-rom.bin', rom/'esp32-v3-rom-app.bin']}
    report = {'passed': False, 'syntheticOnly': True, 'physicalAccess': False,
              'inputs': inputs, 'cases': {}, 'receivedTrace': 'aggregate only'}
    try:
        for name, run in [('controls', positive), ('rejected-encryption', rejected),
                          ('sdk-flow-order', flow_setup)]:
            with machine(exe, rom, out/name) as host:
                report['cases'][name] = run(host)
        report['passed'] = True
    except Exception as error:
        report['failure'] = str(error)
    finally:
        report['inputsUnchanged'] = all(sha(Path(p)) == value for p, value in inputs.items())
        report['passed'] &= report['inputsUnchanged']
        (out/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps({'passed': report['passed'], 'failure': report.get('failure')}))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
