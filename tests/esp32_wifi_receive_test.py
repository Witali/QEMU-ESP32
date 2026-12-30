#!/usr/bin/env python3
"""Check C2/C3 receive framing through loopback Ethernet and real Wi-Fi DMA."""
import argparse
import hashlib
import json
from pathlib import Path
import socket
import struct
import time
import unittest

import esp32_wifi_services_test as services


class ReceiveTests(unittest.TestCase):
    @staticmethod
    def read_exact(wire, size):
        data = bytearray()
        while len(data) < size:
            chunk = wire.recv(size - len(data))
            if not chunk:
                raise RuntimeError('Ethernet backend closed during a frame')
            data.extend(chunk)
        return bytes(data)

    def receive(self, machine, wire, ethernet, expected):
        # One descriptor with enough room for the largest body, header and
        # RX metadata. The existing service harness retains its 2048-byte slots.
        machine.write(machine.rx_data, b'\xa5' * 4096)
        machine.write(machine.rx_desc, struct.pack('<III', 4095 | (1 << 31),
                                                  machine.rx_data, 0))
        machine.command(f'writel {machine.wifi + machine.rx_register:#x} {machine.rx_desc:#x}')
        wire.sendall(struct.pack('!I', len(ethernet)) + ethernet)
        deadline = time.monotonic() + 5
        while True:
            machine.command('clock_step 1000000')
            flags = struct.unpack('<I', machine.read(machine.rx_desc, 4))[0]
            length = (flags >> 12) & 0xfff
            if length:
                break
            if time.monotonic() >= deadline:
                self.fail('No completed Wi-Fi RX descriptor')
            time.sleep(.005)
        data = machine.read(machine.rx_data, length)
        # Metadata layout differs between chips; check the complete MAC frame
        # at the tail and the untouched bytes after the descriptor's write.
        frame = data[-len(expected):]
        self.assertEqual(frame[0], expected[0])
        self.assertEqual(frame[24:], expected[24:])
        self.assertEqual(frame[4:10], ethernet[:6])
        self.assertEqual(machine.read(machine.rx_data + length, 16), b'\xa5' * 16)
        self.assertLess(length, 4095)

    def test_data_body_limit_and_ordinary_ethernet(self):
        for c2 in (False, True):
            port = services.free_port()
            with self.subTest(c2=c2), services.Machine(c2=c2, wire_port=port) as machine:
                with socket.create_connection(('127.0.0.1', port), 5) as wire:
                    machine.associate()
                    for payload_size in (46, 1500, 2296):
                        ethernet = services.STATION + services.AP + b'\x08\x00' + b'\x5a' * payload_size
                        expected = bytes([8]) + bytes(23) + services.LLC + b'\x5a' * payload_size + bytes(4)
                        self.receive(machine, wire, ethernet, expected)

                    # The first nonconforming MSDU still fits the old host
                    # allocation. Follow it with a valid frame as a same-stream
                    # barrier, so the test observes rejection without a flood.
                    rejected = services.STATION + services.AP + b'\x08\x00' + bytes(2297)
                    wire.sendall(struct.pack('!I', len(rejected)) + rejected)
                    ethernet = services.STATION + services.AP + b'\x08\x00' + b'\x6b' * 46
                    expected = bytes([8]) + bytes(23) + services.LLC + b'\x6b' * 46 + bytes(4)
                    self.receive(machine, wire, ethernet, expected)

    def test_action_body_has_no_snap_and_keeps_its_tail(self):
        for c2 in (False, True):
            port = services.free_port()
            with self.subTest(c2=c2), services.Machine(c2=c2, wire_port=port) as machine:
                with socket.create_connection(('127.0.0.1', port), 5) as wire:
                    machine.associate()
                    for payload_size in (12, 2304):
                        # Broadcast management actions do not solicit an ACK.
                        body = b'\x7f' + b'\x5a' * (payload_size - 5) + b'TAIL'
                        ethernet = bytes([255]) * 6 + services.AP + b'\xa0\x0d' + body + bytes(4)
                        expected = bytes([0xd0]) + bytes(23) + body + bytes(4)
                        self.receive(machine, wire, ethernet, expected)

    def test_action_transmit_preserves_body_and_tunnel_fcs(self):
        for c2 in (False, True):
            port = services.free_port()
            with self.subTest(c2=c2), services.Machine(c2=c2, wire_port=port) as machine:
                with socket.create_connection(('127.0.0.1', port), 5) as wire:
                    machine.associate()
                    for payload_size in (12, 1504, 2304):
                        body = b'\x7f' + b'\x5a' * (payload_size - 5) + b'TAIL'
                        machine.send(0xd0, body)
                        size = struct.unpack('!I', self.read_exact(wire, 4))[0]
                        packet = self.read_exact(wire, size)
                        self.assertEqual(packet[:6], services.AP)
                        self.assertEqual(packet[6:12], services.STATION)
                        self.assertEqual(packet[12] & 0xf0, 0xa0)
                        self.assertEqual(packet[13], 0x0d)
                        self.assertEqual(packet[14:], body + bytes(4))

    def test_unicast_ack_and_filtered_input_leave_dma_available(self):
        for c2 in (False, True):
            port = services.free_port()
            with self.subTest(c2=c2), services.Machine(c2=c2, wire_port=port) as machine:
                with socket.create_connection(('127.0.0.1', port), 5) as wire:
                    machine.associate()
                    body = b'\x7f' + bytes(7) + b'TAIL'
                    action = services.STATION + services.AP + b'\xa0\x0d' + body + bytes(4)
                    self.receive(machine, wire, action, bytes([0xd0]) + bytes(23) + body + bytes(4))
                    size = struct.unpack('!I', self.read_exact(wire, 4))[0]
                    ack = self.read_exact(wire, size)
                    self.assertEqual(ack[:12], services.AP + services.STATION)
                    self.assertEqual(ack[12:], b'\xa0\x1d')
                    cases = [services.STATION + services.AP + b'\xa0\x1d']
                    for field, value in ((12, 0xa1), (0, 4), (6, services.STATION[0])):
                        rejected = bytearray(action)
                        if field == 6:
                            rejected[6:12] = services.STATION
                        else:
                            rejected[field] = value
                        cases.append(bytes(rejected))
                    for packet in cases:
                        wire.sendall(struct.pack('!I', len(packet)) + packet)
                        ordinary = services.STATION + services.AP + b'\x08\x00' + b'\x6b' * 46
                        expected = bytes([8]) + bytes(23) + services.LLC + b'\x6b' * 46 + bytes(4)
                        self.receive(machine, wire, ordinary, expected)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--qemu', required=True)
    parser.add_argument('--bios', required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--temp-root', type=Path, required=True)
    options = parser.parse_args()
    options.expect_debug = None
    services.OPTIONS = options
    options.temp_root.mkdir(parents=True, exist_ok=True)
    result = unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(ReceiveTests))
    report = {'passed': result.wasSuccessful(), 'tests': result.testsRun,
              'failures': [str(case) for case, _ in result.failures],
              'errors': [str(case) for case, _ in result.errors],
              'qemu_sha256': hashlib.sha256(Path(options.qemu).read_bytes()).hexdigest(),
              'test_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
              'scope': __doc__ + ' No guest firmware or external network.'}
    options.output.parent.mkdir(parents=True, exist_ok=True)
    options.output.write_text(json.dumps(report, indent=2) + '\n')
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
