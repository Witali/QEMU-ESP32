#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure fixture/layout controls; no assembler, compiler, guest or network."""

from pathlib import Path
import json
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import test_esp8266_pbus_rom as probe


class PbusRomFixtureTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rom = (ROOT / 'pc-bios/esp8266-rom.bin').read_bytes()
        cls.image = probe.fixture(cls.rom)
        cls.segments = [struct.unpack_from('<8I', cls.image, 52 + 32 * index)
                        for index in range(4)]

    def segment(self, address):
        rows = [row for row in self.segments if row[2] == address]
        self.assertEqual(len(rows), 1)
        row = rows[0]
        return self.image[row[1]:row[1] + row[4]]

    def test_wrong_rom_rejected_with_optimization(self):
        for value in (b'', bytes(65536), self.rom[:-1]):
            with self.subTest(size=len(value)), self.assertRaises(RuntimeError):
                probe.fixture(value)

    def test_exact_rom_and_elf_header(self):
        header = struct.unpack_from('<16sHHIIIIIHHHHHH', self.image)
        self.assertEqual(header[0][:7], b'\x7fELF\x01\x01\x01')
        self.assertEqual((header[2], header[4], header[10]), (94, 0x40100100, 4))
        self.assertEqual(self.segment(0x40000000), self.rom)
        for row in self.segments:
            self.assertEqual(row[0], 1)
            self.assertEqual(row[2], row[3])
            self.assertEqual(row[4], row[5])
            self.assertLessEqual(row[1] + row[4], len(self.image))

    def test_distinct_mailbox_and_supplied_selector_table(self):
        self.assertEqual(self.segment(0x3ffe8000), bytes(64))
        self.assertEqual(self.segment(0x3fffcce0), bytes([0, 2, 4, 5, 7, 9, 11, 12]))
        self.assertEqual(probe.EXPECTED,
                         [0x8266b053, 0x81, 0x5029, 0x1c000000, 0x55,
                          0x81, 0x1ff, 0x1ff, 0x01550200, 0xffe1])

    def test_actual_call_sites_and_wait_are_encoded(self):
        code = self.segment(0x40100000)
        pool = struct.unpack('<64I', code[:0x100])
        self.assertEqual(pool.count(0x4000747c), 3)
        self.assertEqual(pool.count(0x400074d8), 5)
        self.assertEqual((len(code) - 0x100) % 3, 0)
        instructions = [int.from_bytes(code[i:i + 3], 'little')
                        for i in range(0x100, len(code), 3)]
        self.assertEqual(instructions.count(0x0000c0), 8)
        self.assertEqual(instructions[-2:], [0x007f00, 0xffff06])

    def test_isolated_cli_prepares_without_a_guest(self):
        with tempfile.TemporaryDirectory(prefix='pbus-fixture-') as folder:
            output = Path(folder) / 'prepared'
            result = subprocess.run([sys.executable, '-I', '-B', '-S',
                str(ROOT / 'tools/test_esp8266_pbus_rom.py'), '--rom',
                str(ROOT / 'pc-bios/esp8266-rom.bin'), '--out', str(output),
                '--prepare-only'], capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 0)
            report = json.loads((output / 'report.json').read_bytes())
            self.assertTrue(report['passed'])
            self.assertFalse(report['executed'])
            self.assertEqual((output / 'pbus-rom-call.elf').read_bytes(), self.image)


if __name__ == '__main__':
    unittest.main()
