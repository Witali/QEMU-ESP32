#!/usr/bin/env python3
"""Independent finite HIDS wire controls on stopped ESP32 UART2 and QMP.

The public restore fixture simulates host admission, not SMP or a cipher.
Run the unchanged keyboard and four-profile controllers separately.
"""
import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path
import socket
import uuid

from test_bt_keyboard_chardev import Host, QMP, UART, le16, sha
from test_bt_profiles_chardev import ProfileHost
from test_esp32_idf6_compat import LIMIT, StoppedQTest, need

PEER = bytes([5, 0, 0, 0, 0, 2])
REPORT_MAP = bytes.fromhex(
    '05 01 09 06 a1 01 85 01 05 07 19 e0 29 e7 15 00 25 01 75 01 95 08 81 02 '
    '75 08 95 01 81 01 05 08 19 01 29 05 75 01 95 05 91 02 75 03 95 01 91 01 '
    '05 07 19 00 29 df 15 00 26 df 00 75 08 95 06 81 00 c0')


class AggregateQTest(StoppedQTest):
    """Keep the existing bounded RPC reader, without persisting read values.

    In particular, HCI LE Rand output must remain in memory, never in the
    inherited raw QTest transcript. Common/old controllers are unchanged.
    """
    def _read(self):
        pending = bytearray()
        try:
            with (self.folder/'qtest-received.bin').open('wb') as log:
                log.write(b'Raw QTest responses omitted; aggregate counters only.\n')
                try:
                    while True:
                        raw = os.read(self.proc.stdout.fileno(), 4096)
                        if raw == b'':
                            self.eof.set()
                            need(not pending, 'Partial QTest response at actual EOF')
                            return
                        self.received_bytes += len(raw)
                        need(self.received_bytes <= LIMIT, 'QTest stdout size bound')
                        pending.extend(raw)
                        need(len(pending) <= 65536, 'QTest response line bound')
                        while b'\n' in pending:
                            line, _, rest = pending.partition(b'\n')
                            pending = bytearray(rest)
                            self.responses.put_nowait(line.rstrip(b'\r').decode('ascii'))
                finally:
                    log.write(f'receivedBytes={self.received_bytes}\n'.encode('ascii'))
        except BaseException as error:
            self.errors.append('stdout reader: ' + type(error).__name__)


class HidsHost(ProfileHost):
    def __init__(self, vm, monitor):
        Host.__init__(self, vm, monitor)
        self.profile, self.peer, self.le = 'ble-keyboard', PEER, True

    def connect(self, scenario='confirm', flow_before_size=False):
        self.complete(0x0c03)
        self.complete(0x0c01, bytes([255]) * 8)
        if flow_before_size:
            self.complete(0x0c31, b'\x01')
        self.command(0x1002)
        supported = self.packet()
        need(len(supported) == 71 and supported[:7] == b'\x04\x0e\x44\x01\x02\x10\x00' and
             supported[7 + 27] & 0x80 and supported[7 + 2] & 0x80,
             'LE Rand and remote-version supported-command bits')
        self.command(0x2018)
        random = self.packet()
        need(len(random) == 15 and random[:7] == b'\x04\x0e\x0c\x01\x18\x20\x00',
             'Actual QEMU entropy provider returns the standard eight-byte field')
        # Deliberately do not log bytes or infer entropy quality from samples.
        self.property('scenario', scenario)
        self.complete(0x200c, b'\x01\x01')
        ad = bytes.fromhex('02 01 06 07 03 12 18 0f 18 0a 18 03 19 c1 03')
        ad += b'\x0e\x09QEMU BLE Keys'
        need(len(ad) == 30, 'Independent legacy advertising length')
        self.event(0x3e, b'\x02\x01\x00\x00' + PEER + bytes([len(ad)]) + ad + b'\xe2')
        self.complete(0x200c, b'\x00\xff')
        self.status(0x200d, b'\x10\x00\x10\x00\x00\x00' + PEER +
                    b'\x00\x18\x00\x28\x00\x00\x00\xc8\x00\x00\x00\x00\x00')
        self.event(0x3e, b'\x01\x00\x01\x00\x00\x00' + PEER +
                   b'\x18\x00\x00\x00\xc8\x00\x00')
        # The pinned genuine NimBLE host completes these before application CONNECT.
        self.status(0x2016, b'\x01\x00')
        self.event(0x3e, b'\x04\x00\x01\x00\x01' + bytes(7))
        self.status(0x041d, b'\x01\x00')
        self.event(0x0c, b'\x00\x01\x00\x06\xff\xff\x02\x00')

    def encrypt(self, matching=True, status=0):
        fixture = bytearray(range(0x31, 0x41))
        if not matching:
            fixture[0] ^= 1
        self.status(0x2019, b'\x01\x00' + bytes(10) + fixture)
        self.event(8, bytes([status, 1, 0, int(status == 0)]))


@contextmanager
def machine(qemu, rom, folder):
    folder.mkdir()
    name = 'ble-hids-' + uuid.uuid4().hex
    with socket.socket() as reserve:
        reserve.bind(('127.0.0.1', 0))
        port = reserve.getsockname()[1]
    argv = [str(qemu), '-name', name, '-M', 'esp32,audiodev=quiet', '-audiodev', 'none,id=quiet',
            '-accel', 'qtest', '-L', str(rom),
            '-display', 'none', '-monitor', 'none', '-nic', 'none',
            '-global', 'driver=esp_soc.uart,property=fast-rx,value=on',
            '-serial', 'null', '-serial', 'null', '-qtest', 'stdio',
            '-qtest-log', 'none', '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off',
            '-chardev', 'bt-test,id=bt,profile=ble-keyboard', '-serial', 'chardev:bt']
    (folder/'argv.json').write_text(json.dumps(argv, indent=2) + '\n')
    vm, monitor, normal = AggregateQTest(argv, folder), None, False
    try:
        monitor = QMP(port)
        need(monitor.call('query-name').get('name') == name, 'Exact owned HIDS monitor identity')
        yield HidsHost(vm, monitor)
        monitor.call('quit')
        need(vm.proc.wait(timeout=4) == 0, 'Natural QMP exit')
        need(vm.eof.wait(2), 'Actual QTest EOF')
        normal = True
    finally:
        if monitor:
            monitor.close()
        vm.close(expected_exit=normal)
        need(not vm.errors, 'QTest controller failure')


def positive(host):
    need(host.property('profile') == 'ble-keyboard', 'Explicit CLI profile')
    need(host.property('status').startswith('synthetic-v3 '), 'Explicit diagnostic boundary')
    host.property('keys', '02 04 00 00 00 00 00', error=True)
    host.connect()
    host.att(b'\x0a\x15\x00', b'\x01\x0a\x15\x00\x0f')
    host.att(b'\x06\x1b\x00\x1b\x00\x4d\x2a' + bytes(8),
             b'\x01\x06\x1b\x00\x0a')
    host.att(b'\x10\x10\x00\x25\x00\x00\x28',
             b'\x11\x06\x10\x00\x25\x00\x12\x18')
    host.encrypt(False, 6)
    host.property('keys', '02 04 00 00 00 00 00', error=True)
    host.encrypt()
    host.att(b'\x02\x00\x01', b'\x03\x17\x00')
    host.att(b'\x0a\x13\x00', b'\x0b\x11\x01\x00\x00')
    host.att(b'\x0a\x11\x00', b'\x0b\x09\x00\x0c\x00\x0f\x18')
    for offset in range(0, len(REPORT_MAP), 22):
        request = b'\x0a\x15\x00' if offset == 0 else b'\x0c\x15\x00' + le16(offset)
        host.att(request, bytes([0x0b if offset == 0 else 0x0d]) + REPORT_MAP[offset:offset+22])
    host.att(b'\x0c\x15\x00\x42\x00', b'\x0d')
    host.att(b'\x0a\x1d\x00', b'\x0b\x01\x01')
    host.att(b'\x0a\x20\x00', b'\x0b\x01\x02')
    host.property('keys', '02 04 00 00 00 00 00', error=True)
    host.att(b'\x12\x1c\x00\x01\x00', b'\x13')
    host.property('keys', '02 04 00 00 00 00 00')
    pressed = b'\x02\x00\x04' + bytes(5)
    host.acl(4, b'\x1b\x1b\x00' + pressed)
    host.att(b'\x0a\x1b\x00', b'\x0b' + pressed)
    host.property('keys', '00 00 00 00 00 00 00')
    host.acl(4, b'\x1b\x1b\x00' + bytes(8))
    host.att(b'\x12\x1f\x00\x05', b'\x13')
    host.att(b'\x0a\x25\x00', b'\x0b\x05')
    host.l2cap(4, b'\x52\x19\x00\x02')  # Invalid command stays silent.
    host.quiet()
    host.att(b'\x0a\x19\x00', b'\x0b\x01')
    host.l2cap(4, b'\x52\x19\x00\x00')
    host.property('keys', '00 04 00 00 00 00 00', error=True)
    host.att(b'\x12\x23\x00\x01\x00', b'\x13')
    host.property('keys', '00 04 00 00 00 00 00')
    host.acl(4, b'\x1b\x22\x00\x00\x00\x04' + bytes(5))
    host.l2cap(4, b'\x52\x17\x00\x00')
    host.property('keys', '00 00 00 00 00 00 00', error=True)
    host.l2cap(4, b'\x52\x17\x00\x01')
    host.property('keys', '00 00 00 00 00 00 00')
    host.acl(4, b'\x1b\x22\x00' + bytes(8))
    host.finish()
    return {'wirePackets': host.packets, 'mapBytes': len(REPORT_MAP), 'reports': 4}


def negative(host):
    host.connect('reject-encryption')
    host.encrypt(status=5)
    host.event(5, b'\x00\x01\x00\x05')
    need(' linked=0 ' in host.property('status'), 'Authentication failure terminates the link')
    host.property('keys', '00 04 00 00 00 00 00', error=True)
    host.property('disconnect', True, error=True)
    host.quiet()
    host.independent_reset()
    host.quiet()
    return {'wirePackets': host.packets, 'reports': 0}


def flow_setup(host):
    host.connect(flow_before_size=True)
    for _ in range(2):
        host.l2cap(4, b'\x02\x17\x00')
        host.quiet()
    need('host_pending=0' in host.property('status'), 'Unconfigured host has no charged buffers')
    host.complete(0x0c33, b'\x80\x00\x00\x01\x00\x00\x00')
    host.acl(4, b'\x03\x17\x00')
    need('host_pending=1' in host.property('status'), 'Exactly one host buffer charged')
    host.quiet()
    host.command(0x0c33, b'\x40\x00\x00\x03\x00\x00\x00')
    host.event(0x0e, b'\x01\x33\x0c\x12')
    need('host_pending=1' in host.property('status'), 'Rejected resize preserves outstanding credit')
    host.quiet()
    host.command(0x0c35, b'\x01\x01\x00\x01\x00')
    host.acl(4, b'\x03\x17\x00')  # No Command Complete for Host Completed.
    need('host_pending=1' in host.property('status'), 'Second reply charges the released buffer')
    host.quiet()
    host.command(0x0c35, b'\x01\x01\x00\x01\x00')
    host.quiet()
    need('host_pending=0' in host.property('status'), 'Host Completed is silent and releases credit')
    host.complete(0x0c03)
    host.complete(0x0c31, b'\x01')
    host.complete(0x0c33, b'\x80\x00\x00\x01\x00\x00\x00')
    host.quiet()
    need(' linked=0 ' in host.property('status'), 'HCI reset cleared the fixture link')
    return {'wirePackets': host.packets, 'heldReplies': 2, 'hostBuffers': 1}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    exe, rom, out = args.qemu.resolve(), args.rom_dir.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    helpers = [Path(__file__), Path(__file__).with_name('test_bt_keyboard_chardev.py'),
               Path(__file__).with_name('test_bt_profiles_chardev.py'),
               Path(__file__).with_name('test_esp32_idf6_compat.py')]
    inputs = {str(p): sha(p) for p in [exe, *helpers,
              rom/'esp32-v3-rom.bin', rom/'esp32-v3-rom-app.bin']}
    report = {'passed': False, 'syntheticOnly': True, 'physicalAccess': False,
              'inputs': inputs, 'cases': {}, 'receivedTrace': 'redacted; aggregate counters only'}
    try:
        for name, run in [('hids', positive), ('rejected-encryption', negative),
                          ('sdk-flow-order', flow_setup)]:
            with machine(exe, rom, out/name) as host:
                report['cases'][name] = run(host)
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
