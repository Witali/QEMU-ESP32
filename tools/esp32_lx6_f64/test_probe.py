#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Offline protocol checks. No serial dependencies or real device access."""
import io
import json
from pathlib import Path
import struct
import sys
import unittest
import zlib

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import board
from replay import checked_rows
from vectors import forms, instruction, vectors


class FakeROM:
    CHIP_DETECT_MAGIC_REG_ADDR = 1
    MAGIC_VALUE = 2

    def __init__(self, frame):
        self._port = self
        self.data = io.BytesIO(bytes(320) + board.TAG + frame)
        self.events = []

    def connect(self, **kwargs):
        self.events.append('connect')

    def read_reg(self, addr):
        return self.MAGIC_VALUE

    def get_chip_features(self):
        return ['Dual Core']

    def mem_begin(self, *args):
        self.events.append(args)

    def mem_block(self, data, index):
        self.events.append((index, len(data)))

    def mem_finish(self, entry):
        self.events.append(entry)

    def read(self, n):
        return self.data.read(n)

    def reset_input_buffer(self):
        self.data.seek(0, 2)

    def hard_reset(self):
        self.events.append('reset')
        self.data = io.BytesIO(b'SPI_FAST_FLASH_BOOT entry 0x')

    def close(self):
        self.events.append('closed')


class ProbeTests(unittest.TestCase):
    def setUp(self):
        self.inputs = vectors('smoke')
        self.ops = list(forms())
        self.input_crc = zlib.crc32(b''.join(struct.pack('<7I', *r) for r in self.inputs))

    def packet(self, app=0xabab, diff=0, corrupt_input=False, corrupt_control=False):
        payload = struct.pack('<5I', 0xcdcd, app, len(self.inputs), len(self.ops),
                              self.input_crc ^ int(corrupt_input))
        for row in self.inputs:
            payload += struct.pack('<5I', row[0] ^ int(corrupt_control), *row[3:])
            payload += bytes(20 * (len(self.ops) - 1))
        payload += struct.pack('<I', diff)
        return payload + struct.pack('<I', zlib.crc32(payload))

    def validate(self, data):
        return board.validate(data, self.inputs, self.ops, 'smoke', 'test')

    def test_vectors(self):
        self.assertEqual(len({n for n, _, _ in self.ops}), 12)
        self.assertEqual(len({instruction(n, args) for n, args, _ in self.ops}), 54)
        self.assertFalse(set(vectors('basis')) & set(vectors('check')))

    def test_round_trip(self):
        frame = self.packet()
        rom = FakeROM(frame)
        received = board.transfer(rom, bytes(1028), board.ADDR, len(frame))
        self.assertEqual(rom.events, ['connect', (1028, 2, 1024, board.ADDR),
                                      (0, 1024), (1, 4), board.ADDR, 'reset', 'closed'])
        receipt = json.loads(json.dumps(self.validate(received)))
        self.assertEqual(checked_rows(receipt)[0], self.inputs)
        receipt['results'][1][0] ^= 1
        with self.assertRaisesRegex(RuntimeError, 'CRC'):
            checked_rows(receipt)

    def test_wrong_chip(self):
        rom = FakeROM(b'')
        rom.get_chip_features = lambda: ['Single Core']
        with self.assertRaisesRegex(RuntimeError, 'dual-core'):
            board.transfer(rom, bytes(4), board.ADDR, 0)
        self.assertEqual(rom.events, ['connect', 'reset', 'closed'])

    def test_reset_after_error(self):
        rom = FakeROM(b'')
        def fail(entry):
            raise OSError('simulated transport failure')
        rom.mem_finish = fail
        with self.assertRaises(OSError):
            board.transfer(rom, bytes(4), board.ADDR, 0)
        self.assertEqual(rom.events[-2:], ['reset', 'closed'])

    def test_reject_bad_data(self):
        frame = self.packet()
        for packet in (frame[:-1], bytes([frame[0] ^ 1]) + frame[1:],
                       self.packet(app=0xcdcd), self.packet(diff=1),
                       self.packet(corrupt_input=True), self.packet(corrupt_control=True)):
            with self.assertRaises(RuntimeError):
                self.validate(packet)


if __name__ == '__main__':
    unittest.main()
