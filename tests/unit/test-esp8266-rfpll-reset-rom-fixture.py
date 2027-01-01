#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure real-ROM reset-sequence fixture controls; no compiler/guest/device."""

import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import test_esp8266_rfpll_reset_rom as probe


class ResetRomFixtureTests(unittest.TestCase):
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

    def test_wrong_rom_rejected_before_any_execution(self):
        for value in (b'', bytes(65536), self.rom[:-1]):
            with self.subTest(size=len(value)), self.assertRaises(RuntimeError):
                probe.fixture(value)

    def test_original_rom_and_separate_nonoverlapping_elf_segments(self):
        h = struct.unpack_from('<16sHHIIIIIHHHHHH', self.image)
        self.assertEqual((h[2], h[4], h[10]), (94, 0x40100100, 5))
        self.assertEqual(self.segment(0x40000000), self.rom)
        ranges = []
        for row in self.segments:
            self.assertEqual((row[0], row[2], row[4]), (1, row[3], row[5]))
            self.assertLessEqual(row[1] + row[4], len(self.image))
            ranges.append((row[2], row[2] + row[4]))
        ordered = sorted(ranges)
        self.assertTrue(all(a[1] <= b[0] for a, b in zip(ordered, ordered[1:])))

    def test_exact_original_callback_entries_without_reg1_readback(self):
        table = self.segment(0x3ffe9000)
        self.assertEqual(struct.unpack_from('<I', table, 144)[0], 0x40007268)
        self.assertEqual(struct.unpack_from('<I', table, 152)[0], 0x400072d8)
        self.assertEqual(self.segment(0x3fffc730), struct.pack('<I', 0x3ffe9000))
        self.assertEqual(self.segment(0x3ffe8000), bytes(128))
        self.assertEqual(probe.EXPECTED, [probe.DONE, 0xa5, 0xc0, 0x35, 0x44])

    def test_actual_function_call_and_exact_seed_read_counts(self):
        code = self.segment(0x40100000)
        pool = struct.unpack('<64I', code[:0x100])
        self.assertEqual(pool.count(0x40007868), 1)
        self.assertEqual(pool.count(0x40007268), 4)
        self.assertEqual(pool.count(0x400072d8), 2)
        self.assertEqual(pool.count(0x400078dc), 0)
        self.assertEqual((len(code) - 0x100) % 3, 0)
        ops = [int.from_bytes(code[i:i+3], 'little') for i in range(0x100, len(code), 3)]
        self.assertEqual(ops.count(0x0000c0), 7)
        self.assertEqual(ops[-2:], [0x007f00, 0xffff06])

    def test_isolated_prepare_cli_never_starts_qemu(self):
        with tempfile.TemporaryDirectory(prefix='rfpll-reset-fixture-') as folder:
            out = Path(folder) / 'prepared'
            result = subprocess.run([sys.executable, '-I', '-B', '-S',
                str(ROOT / 'tools/test_esp8266_rfpll_reset_rom.py'), '--rom',
                str(ROOT / 'pc-bios/esp8266-rom.bin'), '--out', str(out), '--prepare-only'],
                capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 0)
            report = json.loads((out / 'report.json').read_bytes())
            self.assertTrue(report['passed'])
            self.assertFalse(report['executed'])
            self.assertFalse(report['sdkBootQualified'])
            self.assertFalse(report['physicalRfPllResetQualified'])
            self.assertEqual((out / 'rfpll-reset-rom-call.elf').read_bytes(), self.image)


if __name__ == '__main__':
    unittest.main()
