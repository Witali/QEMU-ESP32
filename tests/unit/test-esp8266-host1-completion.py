#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Always-on completion-event versus post-stop-counter controls; no guest."""

from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from esp8266_station_evidence import require_initial_host1_completion as check_source
from esp8266_station_evidence import INITIAL_HOST1_COMPLETION, MAX_LOG_CHARACTERS
# The frozen compiler export uses LF even when the checkout uses CRLF.
SOURCE = (ROOT / 'hw/misc/esp8266_sar.c').read_bytes().replace(b'\r\n', b'\n')


def check(result, log):
    return check_source(result, log, SOURCE)


class Host1CompletionTests(unittest.TestCase):
    def result(self, count=0):
        return dict(experimentalRfI2cHost1Approx=True, modelRfI2cHost1Completions=count)

    def test_zero_post_stop_counter_requires_real_event(self):
        evidence = check(self.result(), INITIAL_HOST1_COMPLETION + '\n')
        self.assertEqual(evidence['initialCommandCompletionEvents'], 1)
        self.assertEqual(evidence['postStopCounter'], 0)
        self.assertFalse(evidence['firstPanicCounterSnapshot'])
        self.assertFalse(evidence['physicalBehaviorQualified'])

    def test_nonzero_counter_is_not_substituted_for_event(self):
        with self.assertRaises(RuntimeError):
            check(self.result(1), '')

    def test_multiple_events_and_actual_max_counter_are_preserved(self):
        evidence = check(self.result(0xffffffff), (INITIAL_HOST1_COMPLETION + '\n') * 2)
        self.assertEqual(evidence['initialCommandCompletionEvents'], 2)
        self.assertEqual(evidence['postStopCounter'], 0xffffffff)

    def test_boolean_missing_and_out_of_range_counts_rejected(self):
        for value in (None, False, True, -1, 1 << 32, 1.0, '1'):
            with self.subTest(value=value), self.assertRaises(RuntimeError):
                check(self.result(value), INITIAL_HOST1_COMPLETION)

    def test_profile_must_be_explicit_boolean_true(self):
        for value in (None, False, 1, 'on'):
            result = self.result()
            result['experimentalRfI2cHost1Approx'] = value
            with self.subTest(value=value), self.assertRaises(RuntimeError):
                check(result, INITIAL_HOST1_COMPLETION)

    def test_wrong_command_and_partial_or_prefixed_lines_rejected(self):
        for text in (INITIAL_HOST1_COMPLETION[:-1], INITIAL_HOST1_COMPLETION + '0',
                     'prefix ' + INITIAL_HOST1_COMPLETION,
                     INITIAL_HOST1_COMPLETION.replace('1280062', '1280063')):
            with self.subTest(text=text), self.assertRaises(RuntimeError):
                check(self.result(), text)

    def test_log_type_and_bound_are_always_on(self):
        for value in (None, b'', 'x' * (MAX_LOG_CHARACTERS + 1)):
            with self.subTest(kind=type(value).__name__), self.assertRaises(RuntimeError):
                check(self.result(), value)

    def test_original_result_is_not_mutated_or_relabelled(self):
        original = self.result()
        original['diagnosticPassed'] = False
        before = dict(original)
        check(original, INITIAL_HOST1_COMPLETION)
        self.assertEqual(original, before)
        self.assertFalse(original['diagnosticPassed'])

    def test_completion_must_precede_actual_first_rejection(self):
        result = self.result()
        result['firstInvalidAccess'] = dict(operation='read', address='0x60009a2c', bytes=4)
        rejected = "Invalid read at addr 0x60009A2C, size 4, region '(null)', reason: rejected"
        evidence = check(result, INITIAL_HOST1_COMPLETION + '\n' + rejected + '\n')
        self.assertEqual(evidence['completionsBeforeFirstGenericRejection'], 1)
        self.assertEqual(evidence['firstGenericRejection'], result['firstInvalidAccess'])
        with self.assertRaises(RuntimeError):
            check(result, rejected + '\n' + INITIAL_HOST1_COMPLETION + '\n')

    def test_reported_rejection_must_match_actual_log(self):
        rejected = 'Invalid write at addr 0x60009a2c, size 4'
        with self.assertRaises(RuntimeError):
            check(self.result(), INITIAL_HOST1_COMPLETION + '\n' + rejected)
        result = self.result()
        result['firstInvalidAccess'] = dict(operation='read', address='0x60009a2c', bytes=4)
        with self.assertRaises(RuntimeError):
            check(result, INITIAL_HOST1_COMPLETION + '\n' + rejected)

    def test_wrong_or_untyped_source_authority_rejected(self):
        for value in (None, '', b'', SOURCE[:-1]):
            with self.subTest(kind=type(value).__name__), self.assertRaises(RuntimeError):
                check_source(self.result(), INITIAL_HOST1_COMPLETION, value)


if __name__ == '__main__':
    unittest.main()
