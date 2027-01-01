#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure ROM/callback/ELF fixture controls; no compiler or guest."""

import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import test_esp8266_rf_channel_rom as probe


class ChannelRomFixtureTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rom = (ROOT / 'pc-bios/esp8266-rom.bin').read_bytes()
        cls.image = probe.fixture(cls.rom)
        cls.segments = [struct.unpack_from('<8I', cls.image, 52 + 32 * i) for i in range(5)]

    def segment(self, address):
        rows = [row for row in self.segments if row[2] == address]
        self.assertEqual(len(rows), 1)
        row = rows[0]
        return self.image[row[1]:row[1] + row[4]]

    def test_wrong_rom_rejected_under_optimization(self):
        for value in (b'', bytes(65536), self.rom[:-1]):
            with self.subTest(size=len(value)), self.assertRaises(RuntimeError):
                probe.fixture(value)

    def test_elf_header_rom_and_nonoverlapping_segments(self):
        header = struct.unpack_from('<16sHHIIIIIHHHHHH', self.image)
        self.assertEqual((header[2], header[4], header[10]), (94, 0x40100100, 5))
        self.assertEqual(self.segment(0x40000000), self.rom)
        ranges = []
        for row in self.segments:
            self.assertEqual((row[0], row[2], row[4]), (1, row[3], row[5]))
            self.assertLessEqual(row[1] + row[4], len(self.image))
            ranges.append((row[2], row[2] + row[4]))
        ordered = sorted(ranges)
        self.assertTrue(all(a[1] <= b[0] for a, b in zip(ordered, ordered[1:])))

    def test_exact_callback_table_and_distinct_synthetic_data(self):
        table = self.segment(0x3ffe9000)
        self.assertEqual(struct.unpack_from('<I', table, 144)[0], 0x40007268)
        self.assertEqual(struct.unpack_from('<I', table, 152)[0], 0x400072d8)
        self.assertEqual(self.segment(0x3fffc730), struct.pack('<I', 0x3ffe9000))
        data = self.segment(0x3ffe8000)
        self.assertEqual(data[:64], bytes(64))
        self.assertEqual(data[64:67], bytes([0x35, 0xa6, 0x7c]))
        self.assertEqual(probe.EXPECTED, [0x8266c653, 23, 0x35, 0xa6, 0x7c, 0x44])

    def test_real_calls_and_wait_are_present(self):
        code = self.segment(0x40100000)
        pool = struct.unpack('<64I', code[:0x100])
        self.assertEqual(pool.count(0x400078dc), 1)
        self.assertEqual(pool.count(0x40007268), 5)
        self.assertEqual(pool.count(0x400072d8), 1)
        self.assertEqual((len(code) - 0x100) % 3, 0)
        ops = [int.from_bytes(code[i:i+3], 'little') for i in range(0x100, len(code), 3)]
        self.assertEqual(ops.count(0x0000c0), 7)
        self.assertEqual(ops[-2:], [0x007f00, 0xffff06])

    def test_isolated_cli_prepares_without_qemu(self):
        with tempfile.TemporaryDirectory(prefix='rf-channel-fixture-') as folder:
            out = Path(folder) / 'prepared'
            result = subprocess.run([sys.executable, '-I', '-B', '-S',
                str(ROOT / 'tools/test_esp8266_rf_channel_rom.py'), '--rom',
                str(ROOT / 'pc-bios/esp8266-rom.bin'), '--out', str(out), '--prepare-only'],
                capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 0)
            report = json.loads((out / 'report.json').read_bytes())
            self.assertTrue(report['passed'])
            self.assertFalse(report['executed'])
            self.assertEqual((out / 'rf-channel-rom-call.elf').read_bytes(), self.image)


if __name__ == '__main__':
    unittest.main()
