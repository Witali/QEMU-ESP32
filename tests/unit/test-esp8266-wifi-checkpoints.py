#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure synthetic UART framing controls; no firmware, serial or guest."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'tools'))
from parse_esp8266_wifi_checkpoints import decode, normalize

FRAME=b'ESP8266_DIAG seq=0 phase=app_enter rc=0 rtc710=00000000 rf5e8=00000000 cpu=00000000 cnt0=00000001 cnt1=00000002'
TAIL=b'ESP8266_DIAG_COMPLETE\n'

class Framing(unittest.TestCase):
    def test_exact_initial_recovery(self):
        data,prefix=normalize(b'boot noise'+FRAME+b'\r\n'+TAIL)
        self.assertEqual(prefix,10)
        self.assertEqual(data,FRAME+b'\n'+TAIL)
        self.assertTrue(decode(data)['complete'])

    def test_clean_input(self):
        self.assertEqual(normalize(FRAME+b'\n'+TAIL)[1],0)

    def test_no_later_line_recovery(self):
        with self.assertRaises(RuntimeError):normalize(b'boot\n'+FRAME+b'\n')

    def test_duplicate_initial_rejected(self):
        with self.assertRaises(RuntimeError):normalize(FRAME+b'\n'+FRAME+b'\n')

    def test_corrupt_overlong_or_ambiguous(self):
        for value in (b'x'*4097+FRAME+b'\n',FRAME.replace(b'rc=0',b'rc=1')+b'\n',
                      b'ESP8266_DIAG partial'+FRAME+b'\n',FRAME[:-1]+b'\n'):
            with self.subTest(length=len(value)):
                with self.assertRaises(RuntimeError):normalize(value)

    def test_record_bounds(self):
        for value in (FRAME+b'\n'+FRAME+b'\n',FRAME.replace(b'seq=0',b'seq=48')+b'\n',
                      FRAME.replace(b'rc=0',b'rc=2147483648')+b'\n',b'x'*262145):
            with self.subTest(length=len(value)):
                with self.assertRaises(RuntimeError):decode(value)

    def test_rf_record_join(self):
        value=decode(FRAME+b'\nESP8266_DIAG_RF seq=0 phase=app_enter rf5a0=12345678\n'+TAIL)
        self.assertEqual(value['records'][0]['rf5a0'],0x12345678)
        with self.assertRaises(RuntimeError):decode(b'ESP8266_DIAG_RF seq=0 phase=app_enter rf5a0=00000000\n')

    def test_partial_and_unknown_records(self):
        self.assertEqual(decode(FRAME[:-1])['records'],[])
        for value in (b'ESP8266_DIAG invalid\n',TAIL+TAIL,FRAME.replace(b'app_enter',b'unknown')+b'\n'):
            with self.assertRaises(RuntimeError):decode(value)

if __name__=='__main__':unittest.main()
