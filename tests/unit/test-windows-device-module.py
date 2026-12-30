#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check the PE import generator without running or loading the input image."""

import importlib.util
from pathlib import Path
import struct
import unittest

spec = importlib.util.spec_from_file_location(
    'device_module', Path(__file__).parents[2] / 'scripts/windows-device-module.py')
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def fixture(bits):
    image = bytearray(0x800)
    image[:2] = b'MZ'
    struct.pack_into('<I', image, 0x3c, 0x80)
    image[0x80:0x84] = b'PE\0\0'
    optional_size = 240 if bits == 64 else 224
    struct.pack_into('<HHIIIHH', image, 0x84, 0x8664 if bits == 64 else 0x14c,
                     3, 0, 0, 0, optional_size, 2)
    struct.pack_into('<H', image, 0x98, 0x20b if bits == 64 else 0x10b)
    struct.pack_into('<I', image, 0x98 + (108 if bits == 64 else 92), 16)
    struct.pack_into('<II', image, 0x98 + (112 if bits == 64 else 96), 0x1000, 0x100)
    for i, (name, rva, raw, flags) in enumerate([
            (b'.rdata', 0x1000, 0x400, 0x40000040),
            (b'.text', 0x2000, 0x600, 0x60000020),
            (b'.bss', 0x3000, 0, 0xc0000080)]):
        header = 0x98 + optional_size + i * 40
        image[header:header + len(name)] = name
        struct.pack_into('<IIII', image, header + 8, 0x200, rva,
                         0x200 if raw else 0, raw)
        struct.pack_into('<I', image, header + 36, flags)
    struct.pack_into('<IIIII', image, 0x414, 2, 2, 0x1040, 0x1048, 0x1050)
    struct.pack_into('<II', image, 0x440, 0x2000, 0x3000)
    struct.pack_into('<II', image, 0x448, 0x1060, 0x1070)
    struct.pack_into('<HH', image, 0x450, 0, 1)
    image[0x460:0x460 + 14] = b'host_function\0'
    image[0x470:0x470 + 10] = b'host_data\0'
    return image


class ExportTests(unittest.TestCase):
    def test_function_and_bss_data(self):
        for bits in (32, 64):
            with self.subTest(bits=bits):
                self.assertEqual(module.pe_exports(fixture(bits)),
                                 (bits, [('host_data', True), ('host_function', False)]))

    def test_truncation(self):
        for end in (0, 2, 0x3e, 0x82, 0x98, 0x180, 0x420, 0x475):
            with self.subTest(end=end):
                with self.assertRaises(ValueError):
                    module.pe_exports(fixture(64)[:end])

    def test_invalid_ordinal(self):
        image = fixture(64)
        struct.pack_into('<H', image, 0x450, 2)
        with self.assertRaisesRegex(ValueError, 'ordinal'):
            module.pe_exports(image)

    def test_invalid_table_extent(self):
        image = fixture(64)
        struct.pack_into('<I', image, 0x414, 0xffffffff)
        with self.assertRaisesRegex(ValueError, 'extent'):
            module.pe_exports(image)

    def test_forwarder_rejected(self):
        image = fixture(64)
        struct.pack_into('<I', image, 0x440, 0x1080)
        with self.assertRaisesRegex(ValueError, 'Forwarded'):
            module.pe_exports(image)

    def test_unknown_symbol_section(self):
        image = fixture(64)
        struct.pack_into('<I', image, 0x440, 0x9000)
        with self.assertRaisesRegex(ValueError, 'section'):
            module.pe_exports(image)

    def test_section_overlap(self):
        image = fixture(64)
        struct.pack_into('<I', image, 0x98 + 240 + 40 + 12, 0x1100)
        with self.assertRaisesRegex(ValueError, 'overlapping'):
            module.pe_exports(image)

    def test_machine_mismatch(self):
        image = fixture(64)
        struct.pack_into('<H', image, 0x84, 0x14c)
        with self.assertRaisesRegex(ValueError, 'machine'):
            module.pe_exports(image)


if __name__ == '__main__':
    unittest.main()
