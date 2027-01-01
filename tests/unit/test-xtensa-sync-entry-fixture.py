#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure entry/return fixture controls, with no compiler, guest or device."""

import copy
from pathlib import Path
import struct
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import xtensa_sync_entry_fixture as fixture


def words_for(expected, intercepted=False):
    words = [0] * fixture.MAILBOX_WORDS
    words[0] = fixture.DONE
    words[2:6] = [expected['returnPc'], expected['stack'],
                  expected['futureHookResult'] if intercepted else expected['fallbackResult'],
                  expected['ps']]
    if not intercepted:
        words[6:14] = [expected['returnPc'], expected['stack']] + expected['arguments']
    words[14] = fixture.CALLEE_SAVED_MARKER
    return words


class EntryFixtureTests(unittest.TestCase):
    def test_three_cores_same_call0_contract_separate_memory_ranges(self):
        for model in fixture.CORES:
            image, expected = fixture.fixture(model)
            h = struct.unpack_from('<16sHHIIIIIHHHHHH', image)
            self.assertEqual(h[2], 94)
            self.assertEqual(h[4], expected['entry'])
            self.assertEqual(expected['stack'] & 15, 0)
            self.assertLess(expected['callerEnd'], expected['hookEntry'])
            self.assertLessEqual(expected['calleeEnd'], expected['codeGuardAddress'] + expected['codeGuardBytes'])
            for key in ('executed', 'hookQualified', 'abiQualified', 'networkingQualified', 'firmwareModified'):
                self.assertFalse(expected[key])

    def test_actual_call_encoding_and_dense_entry_return(self):
        for model in fixture.CORES:
            image, expected = fixture.fixture(model)
            iram = fixture.CORES[model][0]
            at = 0x100 + expected['callSite'] - iram
            word = int.from_bytes(image[at:at + 3], 'little')
            self.assertEqual(fixture.decode_call0(expected['callSite'], word), expected['hookEntry'])
            self.assertEqual(expected['returnPc'], expected['callSite'] + 3)
            at = 0x100 + expected['hookEntry'] - iram
            self.assertEqual(image[at:at + 2], b'\x3d\xf0')
            at = 0x100 + expected['calleeEnd'] - iram
            self.assertEqual(image[at - 2:at], b'\x0d\xf0')

    def test_operand_extremes_and_reject_unrepresentable_values(self):
        pc = 0x40100401
        base = (pc & ~3) + 4
        for displacement in (-(1 << 17), -1, 0, 1, (1 << 17) - 1):
            target = base + displacement * 4
            self.assertEqual(fixture.decode_call0(pc, fixture.call0_word(pc, target)), target)
        for target in (base + 1, base - (1 << 19) - 4, base + (1 << 19), True):
            with self.assertRaises(ValueError):
                fixture.call0_word(pc, target)
        with self.assertRaises(ValueError):
            fixture.decode_call0(pc, 0)

    def test_complete_ordinary_and_future_intercepted_snapshot(self):
        _, expected = fixture.fixture('esp8266')
        original = copy.deepcopy(expected)
        for intercepted in (False, True):
            words = words_for(expected, intercepted)
            before = words.copy()
            self.assertTrue(fixture.check_mailbox(words, expected, fixture.STACK_CANARY,
                                                 intercepted=intercepted))
            self.assertEqual(words, before)
        self.assertEqual(expected, original)

    def test_every_mailbox_gate_rejects_corruption(self):
        _, expected = fixture.fixture('esp8266')
        for intercepted in (False, True):
            for index in range(fixture.MAILBOX_WORDS):
                words = words_for(expected, intercepted)
                words[index] ^= 1
                with self.subTest(intercepted=intercepted, index=index), self.assertRaises(ValueError):
                    fixture.check_mailbox(words, expected, fixture.STACK_CANARY, intercepted=intercepted)

    def test_type_completeness_canary_and_unknown_core_rejected(self):
        _, expected = fixture.fixture('esp8266')
        for words in ([], [False] * 16, [0x100000000] * 16):
            with self.assertRaises(ValueError):
                fixture.check_mailbox(words, expected, fixture.STACK_CANARY)
        for canary in (b'', fixture.STACK_CANARY[:-1], bytearray(fixture.STACK_CANARY)):
            with self.assertRaises(ValueError):
                fixture.check_mailbox(words_for(expected), expected, canary)
        with self.assertRaises(ValueError):
            fixture.fixture('esp32c3')


if __name__ == '__main__':
    unittest.main()
