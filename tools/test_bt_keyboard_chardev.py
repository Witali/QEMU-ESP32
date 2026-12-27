#!/usr/bin/env python3
"""Synthetic H4/HID wire checks through the real classic ESP32 UART2.

Explicit candidate only; no firmware, physical input, radio or host audio.
The independent wire expectations follow Core 6.0 and HID Profile 1.1.2.
"""
import argparse
from contextlib import contextmanager
import hashlib
import json
from pathlib import Path
import socket
import struct
import subprocess
import time

from test_esp32_idf6_compat import StoppedQTest, need

UART = 0x3ff6e000
PEER = bytes([1, 0, 0, 0, 0, 2])  # Fixed public fixture, never host identity.
BLOCKER = 'Synthetic Bluetooth test session'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def le16(value):
    return struct.pack('<H', value)


class QMP:
    def __init__(self, port):
        deadline = time.monotonic() + 4
        while True:
            try:
                self.socket = socket.create_connection(('127.0.0.1', port), 1)
                break
            except OSError:
                need(time.monotonic() < deadline, 'QMP startup deadline')
                time.sleep(.02)
        self.socket.settimeout(4)
        self.stream = self.socket.makefile('rwb')
        self.ident = 0
        need('QMP' in json.loads(self.stream.readline()), 'QMP greeting')
        self.call('qmp_capabilities')

    def call(self, command, error=False, **arguments):
        self.ident += 1
        message = {'execute': command, 'arguments': arguments, 'id': self.ident}
        self.stream.write((json.dumps(message) + '\r\n').encode())
        self.stream.flush()
        while True:
            raw = self.stream.readline(65536)
            need(raw and len(raw) < 65536, 'QMP EOF/size bound')
            reply = json.loads(raw)
            if reply.get('id') != self.ident:
                continue
            if error:
                need('error' in reply, 'Expected QMP rejection: ' + command)
                return reply['error']
            need('return' in reply, 'QMP failure: ' + str(reply.get('error')))
            return reply['return']

    def close(self):
        self.stream.close()
        self.socket.close()


@contextmanager
def machine(qemu, rom, folder, selected):
    folder.mkdir()
    with socket.socket() as reserve:
        reserve.bind(('127.0.0.1', 0))
        port = reserve.getsockname()[1]
    argv = [str(qemu), '-M', 'esp32', '-accel', 'qtest', '-L', str(rom),
            '-display', 'none', '-monitor', 'none', '-nic', 'none',
            '-global', 'driver=esp_soc.uart,property=fast-rx,value=on', '-serial', 'null',
            '-serial', 'null', '-qtest', 'stdio', '-qtest-log', 'none',
            '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off']
    argv += (['-chardev', 'bt-test,id=bt', '-serial', 'chardev:bt']
             if selected else ['-serial', 'null'])
    (folder/'argv.json').write_text(json.dumps(argv, indent=2) + '\n')
    vm = StoppedQTest(argv, folder)
    monitor = None
    normal = False
    try:
        monitor = QMP(port)
        yield vm, monitor
        monitor.call('quit')
        need(vm.proc.wait(timeout=4) == 0, 'Natural QMP exit')
        need(vm.eof.wait(2), 'Actual QTest EOF')
        normal = True
    finally:
        if monitor:
            monitor.close()
        vm.close(expected_exit=normal)
        need(not vm.errors, 'QTest controller error: ' + repr(vm.errors))


class Host:
    def __init__(self, vm, qmp):
        self.vm, self.qmp = vm, qmp
        self.packets = 0

    def property(self, name, value=None, error=False):
        args = {'path': '/chardevs/bt', 'property': 'x-synthetic-' + name}
        if value is None:
            return self.qmp.call('qom-get', **args)
        return self.qmp.call('qom-set', error=error, value=value, **args)

    def send(self, data):
        for byte in data:
            self.vm.write(UART, byte)

    def take(self, count):
        result = bytearray()
        deadline = time.monotonic() + 3
        while len(result) < count:
            available = self.vm.read(UART + 0x1c) & 255
            if not available:
                need(time.monotonic() < deadline, 'UART2 response deadline')
                self.vm.command('clock_step 1000000')
                continue
            for _ in range(min(available, count - len(result))):
                result.append(self.vm.read(UART) & 255)
        return bytes(result)

    def packet(self):
        kind = self.take(1)[0]
        need(kind in (2, 4), 'H4 packet indicator')
        header = self.take(4 if kind == 2 else 2)
        size = struct.unpack('<H', header[2:])[0] if kind == 2 else header[1]
        need(size <= (128 if kind == 2 else 255), 'H4 bounded payload')
        self.packets += 1
        return bytes([kind]) + header + self.take(size)

    def event(self, code, payload):
        need(self.packet() == bytes([4, code, len(payload)]) + payload,
             'Exact HCI event ' + hex(code))

    def command(self, opcode, data=b''):
        self.send(b'\x01' + le16(opcode) + bytes([len(data)]) + data)

    def complete(self, opcode, data=b''):
        self.command(opcode, data)
        self.event(0x0e, b'\x01' + le16(opcode) + b'\x00')

    def status(self, opcode, data):
        self.command(opcode, data)
        self.event(0x0f, b'\x00\x01' + le16(opcode))

    def l2cap(self, cid, payload):
        body = le16(len(payload)) + le16(cid) + payload
        need(len(body) <= 128, 'Fixture ACL size')
        self.send(b'\x02\x01\x20' + le16(len(body)) + body)
        self.event(0x13, b'\x01\x01\x00\x01\x00')

    def acl(self, cid, payload):
        body = le16(len(payload)) + le16(cid) + payload
        need(self.packet() == b'\x02\x01\x20' + le16(len(body)) + body,
             'Exact L2CAP/HID payload on CID ' + hex(cid))

    def connect(self):
        self.complete(0x0c03)
        # Reset masks SSP events; explicitly enable this transcript's events.
        events = (1, 2, 3, 5, 6, 8, 0x10, 0x18, 0x22, 0x2f,
                  0x31, 0x33, 0x36, 0x3b)
        mask = sum(1 << (event - 1) for event in events)
        self.complete(0x0c01, mask.to_bytes(8, 'little'))
        self.complete(0x0c56, b'\x01')
        self.status(0x0405, PEER + b'\x18\xcc\x01\x00\x00\x00\x01')
        self.event(3, b'\x00\x01\x00' + PEER + b'\x01\x00')
        self.status(0x0411, b'\x01\x00')
        self.event(0x31, PEER)
        self.command(0x042b, PEER + b'\x01\x00\x03')
        self.event(0x0e, b'\x01\x2b\x04\x00' + PEER)
        self.event(0x33, PEER + b'\x40\xe2\x01\x00')
        self.command(0x042c, PEER)
        self.event(0x0e, b'\x01\x2c\x04\x00' + PEER)
        self.event(0x36, b'\x00' + PEER)
        self.event(0x18, PEER + bytes(16) + b'\x05')
        self.event(6, b'\x00\x01\x00')
        self.status(0x0413, b'\x01\x00\x01')
        self.event(8, b'\x00\x01\x00\x01')

    def channel(self, index, denied=False):
        local, peer = 0x40 + index, 0x80 + index
        self.l2cap(1, b'\x02\x21\x04\x00' + le16(0x13 if index else 0x11) + le16(peer))
        self.acl(1, b'\x03\x21\x08\x00' + le16(0 if denied else local) +
                 le16(peer) + le16(4 if denied else 0) + b'\x00\x00')
        if denied:
            return
        packet = self.packet()
        need(packet[:10] == b'\x02\x01\x20\x10\x00\x0c\x00\x01\x00\x04',
             'Configuration request framing')
        ident = packet[10]
        need(packet[11:] == b'\x08\x00' + le16(peer) + b'\x00\x00\x01\x02\x80\x00',
             'Independent Basic MTU128 configuration')
        self.l2cap(1, b'\x04\x22\x08\x00' + le16(local) + b'\x00\x00\x01\x02\x80\x00')
        self.acl(1, b'\x05\x22\x06\x00' + le16(peer) + bytes(4))
        self.l2cap(1, b'\x05' + bytes([ident]) + b'\x06\x00' + le16(local) + bytes(4))

    def boot(self, result=0):
        self.l2cap(0x40, b'\x70')
        self.acl(0x80, bytes([result]))

    def independent_reset(self):
        self.property('reset', True)
        self.vm.write(UART + 0x20, 1 << 17)
        self.vm.write(UART + 0x20, 0)
        need(self.vm.read(UART + 0x1c) & 255 == 0, 'Reset UART2 FIFO')

    def resets(self):
        fields = dict(item.split('=', 1) for item in self.property('status').split()[1:])
        return int(fields['resets'])


def exercise(vm, monitor):
    host = Host(vm, monitor)
    need(host.property('status').startswith('synthetic-v1 '), 'Explicit synthetic status')
    host.property('reset', False, error=True)
    host.property('scenario', 'unknown', error=True)
    host.property('keys', '02 04 00 00 00 00 00', error=True)
    host.connect()
    host.property('scenario', 'reject-auth', error=True)
    host.channel(0)
    host.channel(1, denied=True)
    host.boot()
    host.channel(1)
    pressed = bytes([0xa1, 1, 2, 0, 4, 0, 0, 0, 0, 0])
    host.property('keys', '02 04 00 00 00 00 00')
    host.acl(0x81, pressed)
    host.l2cap(0x40, b'\x41\x01')
    host.acl(0x80, pressed)
    # HID_CONTROL is deliberately outside this no-bond diagnostic subset.
    for operation in (b'\x10', b'\x15'):
        host.l2cap(0x40, operation)
        need(vm.read(UART + 0x1c) & 255 == 0, 'Unsupported HID_CONTROL must be silent')
        need(' linked=1 ' in host.property('status'), 'HID_CONTROL must not disconnect ACL')
    host.property('keys', '00 e0 00 00 00 00 00', error=True)
    host.property('keys', '00 04 04 00 00 00 00', error=True)
    host.property('keys', '00 00 00 00 00 00 00')
    host.acl(0x81, b'\xa1\x01' + bytes(8))
    # Fill the real UART FIFO and bounded model queue; retain every admitted state.
    admitted = []
    for i in range(33):
        usage = 4 + i
        value = f'00 {usage:02x} 00 00 00 00 00'
        reply = monitor.call('qom-set', path='/chardevs/bt',
                             property='x-synthetic-keys', value=value,
                             error=(i == 32)) if i == 32 else None
        if i == 32:
            need(reply is not None, 'Bounded queue must reject by attempt33')
            break
        try:
            host.property('keys', value)
            admitted.append(usage)
        except RuntimeError as error:
            need('QMP failure:' in str(error), 'Unexpected queue controller error')
            break
    need(1 <= len(admitted) < 33, 'Bounded report admission')
    need(vm.read(UART + 0x1c) & 255 == 128, 'Actual FIFO backpressure')
    need(' acl_queue=16 ' in host.property('status'), 'Only a full queue may reject admission')
    host.property('keys', '00 00 00 00 00 00 00', error=True)
    for usage in admitted:
        host.acl(0x81, bytes([0xa1, 1, 0, 0, usage, 0, 0, 0, 0, 0]))
    host.property('keys', '00 00 00 00 00 00 00')
    host.acl(0x81, b'\xa1\x01' + bytes(8))
    need(vm.read(0x3ff4001c) & 255 == 0, 'Console UART0 isolation')
    before_aux = host.property('status')
    monitor.call('chardev-add', id='aux', backend={'type': 'bt-test', 'data': {}})
    reasons = monitor.call('query-migrate').get('blocked-reasons', [])
    need(sum(BLOCKER in reason for reason in reasons) == 2, 'Two explicit instance blockers')
    monitor.call('qom-set', path='/chardevs/aux', property='x-synthetic-reset', value=True)
    need(host.property('status') == before_aux, 'Independent instance reset')
    monitor.call('chardev-remove', id='aux')
    # Xtensa CPU VMState also blocks migration; query all reasons rather than
    # assuming the first migrate error identifies this particular backend.
    reasons = monitor.call('query-migrate').get('blocked-reasons', [])
    need(sum(BLOCKER in reason for reason in reasons) == 1, 'Only live backend blocker remains')
    host.property('disconnect', True)
    host.event(5, b'\x00\x01\x00\x13')
    host.property('keys', '02 04 00 00 00 00 00', error=True)
    host.independent_reset()
    host.property('scenario', 'reject-boot')
    host.connect()
    host.channel(0)
    host.boot(3)
    host.channel(1, denied=True)
    host.property('keys', '02 04 00 00 00 00 00', error=True)
    host.independent_reset()
    host.send(b'\x99')
    host.event(0x10, b'\x01')
    need('fault=1 ' in host.property('status'), 'Terminal framing fault')
    host.independent_reset()
    host.complete(0x0c03)
    before_reset = host.resets()
    monitor.call('system_reset')
    deadline = time.monotonic() + 3
    while host.resets() == before_reset:
        need(time.monotonic() < deadline, 'System reset callback deadline')
        time.sleep(.01)
    need(host.resets() == before_reset + 1, 'Exactly one backend system reset callback')
    need('linked=0 ' in host.property('status'), 'System reset clears fixture link')
    host.complete(0x0c03)
    return {'wirePackets': host.packets, 'queuedReports': len(admitted),
            'bootReportId': 1, 'consoleIsolated': True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + option, type=Path, required=True)
    args = parser.parse_args()
    exe, rom, out = args.qemu.resolve(), args.rom_dir.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    inputs = {str(p): sha(p) for p in [exe, Path(__file__),
              rom/'esp32-v3-rom.bin', rom/'esp32-v3-rom-app.bin']}
    report = {'passed': False, 'source': 'Core6.0/HID1.1.2 synthetic fixtures',
              'inputs': inputs, 'physicalAccess': False}
    try:
        with machine(exe, rom, out/'default', False) as (vm, monitor):
            need(not any(x['label'] == 'bt' for x in monitor.call('query-chardev')),
                 'Default must not instantiate Bluetooth')
            monitor.call('qom-get', error=True, path='/chardevs/bt',
                         property='x-synthetic-status')
            reasons = monitor.call('query-migrate').get('blocked-reasons', [])
            need(not any(BLOCKER in reason for reason in reasons), 'No default backend blocker')
        with machine(exe, rom, out/'selected', True) as (vm, monitor):
            report['transport'] = exercise(vm, monitor)
        for name, extra, phrase in [
            ('logfile', ['-chardev', 'bt-test,id=bad,logfile=' + str(out/'log.bin')], 'logging or replay'),
            ('replay', ['-icount', 'shift=0,rr=record,rrfile=' + str(out/'replay'),
                        '-chardev', 'bt-test,id=bad'], 'logging or replay')]:
            argv = [str(exe), '-M', 'none', '-display', 'none', '-monitor', 'none',
                    '-serial', 'none', '-nic', 'none', *extra]
            proc = subprocess.run(argv, capture_output=True, timeout=10)
            (out/(name+'.stderr')).write_bytes(proc.stderr)
            need(proc.returncode != 0 and phrase.encode() in proc.stderr,
                 'Explicit backend rejection: ' + name)
        report['passed'] = True
    except Exception as error:
        report['failure'] = str(error)
    finally:
        report['inputsUnchanged'] = all(sha(Path(p)) == value for p, value in inputs.items())
        report['passed'] &= report['inputsUnchanged']
        (out/'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({'passed': report['passed'], 'failure': report.get('failure')}))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
