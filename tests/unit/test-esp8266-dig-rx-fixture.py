#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure local-SDK fixture controls; supply --sdk, never start a guest."""

import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import test_esp8266_dig_rx_sdk as probe

SDK_PATH = None


class DigRxFixtureTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if SDK_PATH is None:
            raise RuntimeError('Explicit local --sdk source authority required')
        cls.sdk = SDK_PATH.read_bytes()
        cls.rom = (ROOT / 'pc-bios/esp8266-rom.bin').read_bytes()
        cls.image = probe.fixture(cls.rom, cls.sdk)
        cls.segments = [struct.unpack_from('<8I', cls.image, 52 + 32 * index)
                        for index in range(3)]

    def segment(self, address):
        rows = [row for row in self.segments if row[2] == address]
        self.assertEqual(len(rows), 1)
        row = rows[0]
        return self.image[row[1]:row[1] + row[4]]

    def sdk_payload(self, address, length):
        at = struct.unpack_from('<I', self.sdk, 28)[0]
        size, count = struct.unpack_from('<HH', self.sdk, 42)
        for index in range(count):
            row = struct.unpack_from('<8I', self.sdk, at + index * size)
            if row[0] == 1 and row[2] <= address and address + length <= row[2] + row[4]:
                offset = row[1] + address - row[2]
                return self.sdk[offset:offset + length]
        raise RuntimeError('Independent SDK payload absent')

    def test_wrong_source_rejected_with_optimization(self):
        for value in (b'', bytes(65536), self.rom[:-1]):
            with self.subTest(romBytes=len(value)), self.assertRaises(RuntimeError):
                probe.fixture(value, self.sdk)
        for value in (b'', self.sdk[:-1], bytes(len(self.sdk))):
            with self.subTest(sdkBytes=len(value)), self.assertRaises(RuntimeError):
                probe.fixture(self.rom, value)

    def test_elf_and_isolated_mailbox_layout(self):
        header = struct.unpack_from('<16sHHIIIIIHHHHHH', self.image)
        self.assertEqual(header[0][:7], b'\x7fELF\x01\x01\x01')
        self.assertEqual((header[2], header[4], header[10]), (94, 0x40100100, 3))
        self.assertEqual(self.segment(0x40000000), self.rom)
        self.assertEqual(self.segment(0x3ffe8000), bytes(64))
        self.assertEqual(len(self.segment(0x40100000)), 0x4000)
        for row in self.segments:
            self.assertEqual((row[0], row[2], row[4]), (1, row[3], row[5]))
            self.assertLessEqual(row[1] + row[4], len(self.image))

    def test_exact_leaf_bytes_and_six_pc_relative_literals(self):
        code = self.segment(0x40100000)
        for address, size in ((0x40258c40, 62), (0x40258c84, 45)):
            offset = address - 0x155000 - 0x40100000
            self.assertEqual(code[offset:offset + size], self.sdk_payload(address, size))
        for address, value in {0x40258c3c: 0x60009a2c, 0x4025626c: 0x60009b08,
                               0x40256d54: 0x08000000, 0x40258c80: 0xfff7ffff,
                               0x40256270: 0xf7ffffff, 0x40258bbc: 0x60009b60}.items():
            offset = address - 0x155000 - 0x40100000
            self.assertEqual(struct.unpack_from('<I', code, offset)[0], value)
        self.assertEqual(probe.EXPECTED,
                         [0x8266d652, 0xa52b4567, 0xa5234567, 0x08000800,
                          0xb61234f0, 0xa52b4567, 0x800, 0xb61234f0])

    def test_two_actual_call_targets_and_wait(self):
        code = self.segment(0x40100000)
        pool = struct.unpack('<64I', code[:0x100])
        self.assertEqual(pool.count(0x40103c84), 1)
        self.assertEqual(pool.count(0x40103c40), 1)
        first = code[0x100:0x1000]
        instructions = [int.from_bytes(first[i:i + 3], 'little')
                        for i in range(0, len(first) - 2, 3)]
        self.assertEqual(instructions.count(0x0000c0), 2)
        end = instructions.index(0x007f00)
        self.assertEqual(instructions[end + 1], 0xffff06)

    def test_isolated_cli_prepares_without_a_guest(self):
        with tempfile.TemporaryDirectory(prefix='dig-rx-fixture-') as folder:
            output = Path(folder) / 'prepared'
            result = subprocess.run([sys.executable, '-I', '-B', '-S',
                str(ROOT / 'tools/test_esp8266_dig_rx_sdk.py'), '--rom',
                str(ROOT / 'pc-bios/esp8266-rom.bin'), '--sdk', str(SDK_PATH),
                '--out', str(output), '--prepare-only'], capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 0)
            report = json.loads((output / 'report.json').read_bytes())
            self.assertTrue(report['passed'])
            self.assertFalse(report['executed'])
            self.assertEqual((output / 'dig-rx-sdk-call.elf').read_bytes(), self.image)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument('--sdk', type=Path, required=True)
    options, remaining = parser.parse_known_args()
    SDK_PATH = options.sdk.resolve(strict=True)
    unittest.main(argv=[sys.argv[0]] + remaining)
