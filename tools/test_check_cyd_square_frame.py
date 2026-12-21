#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Host-only negative controls for native square frame comparisons."""

from pathlib import Path
import tempfile
import unittest

from check_cyd_square_frame import compare, lcd, wire_pixels


class SquareFrame(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.path = Path(work.name) / 'frame'
        self.frame = bytearray(240 * 720)
        self.frame[22 * 720:22 * 720 + 3] = b'\xff\0\0'

    def console(self, width):
        self.path.write_bytes(f'P6\n{width} 284\n255\n'.encode() +
                              b''.join(self.frame[y * 720:(y + 1) * 720] +
                                       b'\x7f' * ((width - 240) * 3)
                                       for y in range(240)) +
                              b'\x55' * (width * 44 * 3))

    def test_native_requires_full_console(self):
        self.console(320)
        with self.assertRaises(ValueError):
            lcd(self.path, 240)
        reference = lcd(self.path, 320)
        self.assertEqual(reference, self.frame)
        self.console(240)
        self.assertTrue(compare(lcd(self.path, 240), reference)['passed'])
        self.path.write_bytes(self.path.read_bytes()[:-1])
        with self.assertRaises(ValueError):
            lcd(self.path, 240)

    def test_wire_order(self):
        data = bytearray(240 * 240 * 2)
        data[22 * 480] = 0xf8
        self.path.write_bytes(data)
        self.assertEqual(wire_pixels(self.path), self.frame)
        self.path.write_bytes(data[:-1])
        with self.assertRaises(ValueError):
            wire_pixels(self.path)

    def test_each_region(self):
        for y, region in [(0, 'top'), (21, 'header'), (205, 'field'),
                          (233, 'footer'), (239, 'bottom')]:
            actual = self.frame.copy()
            actual[(y + 1) * 720 - 1] = 1
            result = compare(actual, self.frame)
            self.assertFalse(result['passed'])
            self.assertEqual(result['regions'][region]['mismatches'], 1)
        blank = bytes(240 * 720)
        self.assertFalse(compare(blank, blank)['passed'])
        self.frame[0] = 1
        self.assertFalse(compare(self.frame, self.frame)['passed'])


if __name__ == '__main__':
    unittest.main()
