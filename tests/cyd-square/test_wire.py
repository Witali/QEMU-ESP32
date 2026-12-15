#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Exercise the private source generator and frame matching failure cases."""

import hashlib
from pathlib import Path
import tempfile
import unittest

from wire import match, prepare


class WireTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.directory = Path(tmp.name)
        self.capture = self.directory / 'native.ppm'
        self.log = self.directory / 'wire.log'
        self.frame = bytearray(240 * 240 * 3)
        self.frame[22 * 720] = 255
        self.write_frame()

    def write_frame(self):
        self.capture.write_bytes(b'P6\n240 284\n255\n' + self.frame + b'\x77' * (44 * 720))
        self.digest = hashlib.sha256(self.frame).hexdigest().encode()

    def test_private_output(self):
        target = self.directory / 'panel.c'
        prepare(target)
        body = target.read_text(encoding='utf-8').split('static void st7789_transfer_buf(')[1]
        self.assertLess(body.index('square_wire_observe('), body.index('if (rx)'))
        with self.assertRaises(FileExistsError):
            prepare(target)

    def test_exact_frame(self):
        first = b'CYD_WIRE_RGB 1 ' + b'1' * 64 + b'\n'
        self.log.write_bytes(first + b'CYD_WIRE_RGB 2 ' + self.digest + b'\r\n')
        result = match(self.capture, self.log)
        self.assertTrue(result['passed'])
        self.assertEqual(result['matching_frames'], [2])
        self.assertFalse(match(self.capture, self.log, gradient=True)['passed'])
        self.frame[233 * 720 + 719] = 1
        self.write_frame()
        self.assertFalse(match(self.capture, self.log)['passed'])
        self.log.write_bytes(first + first)
        with self.assertRaises(ValueError):
            match(self.capture, self.log)

    def test_empty_or_wrong_layout(self):
        self.log.write_bytes(b'')
        self.assertFalse(match(self.capture, self.log)['passed'])
        self.frame[-1] = 255
        self.write_frame()
        self.log.write_bytes(b'CYD_WIRE_RGB 1 ' + self.digest + b'\n')
        self.assertFalse(match(self.capture, self.log)['passed'])


if __name__ == '__main__':
    unittest.main()
