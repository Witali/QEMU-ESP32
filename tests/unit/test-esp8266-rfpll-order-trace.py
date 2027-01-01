"""Synthetic post-return order decoder controls; no board or saved capture."""
from pathlib import Path
import importlib.util
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location('rfpll_order', ROOT/'tools/esp8266_rfpll_order_trace.py')
TRACE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(TRACE)


def frame(samples=()):
    # Independent test fixture: R(value, phase, cycle) or W(key, value, phase, cycle).
    rows, previous = [], None
    reads = writes = repeated = 0
    for ordinal, sample in enumerate(samples, 1):
        kind = sample[0]
        if kind == 'R':
            _, value, phase, cycle = sample
            reads += 1
            if previous == (value, phase):
                repeated += 1
                continue
            previous = value, phase
            key, code = 0x620107, 0
        else:
            _, key, value, phase, cycle = sample
            writes += 1
            previous, code = None, 1
        rows.append((ordinal, code, key, value, phase, cycle))
    metadata = f'ESP8266_RFPLL_ORDER_META schema=1 operations={len(samples)} reads={reads} writes={writes} repeated={repeated} limit=128 stored={min(128,len(rows))} dropped={max(0,len(rows)-128)} invalid_phase=0 saturated=0'
    output = [metadata]
    for index, (ordinal, kind, key, value, phase, cycle) in enumerate(rows[:128]):
        output.append(f'ESP8266_RFPLL_ORDER_EVENT seq={index} operation={ordinal} kind={kind} key={key:06x} value={value:02x} phase={phase} cycle={cycle:08x}')
    return ('\n'.join(output)+'\nESP8266_RFPLL_ORDER_COMPLETE\n').encode()


class OrderTraceControls(unittest.TestCase):
    def test_empty_complete(self):
        result = TRACE.decode(frame())
        self.assertEqual(result['operations'], 0)
        self.assertFalse(result['atomicBusOrderCauseResetLatencyOrCalibrationQualified'])

    def test_writes_and_first_unchanged_read_are_kept(self):
        result = TRACE.decode(frame([('R', 5, 1, 0), ('R', 5, 1, 1),
            ('W', 0x630001, 0xf3, 1, 2), ('R', 5, 1, 3), ('R', 5, 1, 4)]))
        self.assertEqual([e['operation'] for e in result['events']], [1, 3, 4])
        self.assertEqual(result['repeatedReads'], 2)
        self.assertEqual(result['writes'], 1)

    def test_changed_values_phases_and_wrapping_cycles(self):
        result = TRACE.decode(frame([('R', 0, 1, 0xffffffff), ('R', 128, 1, 0),
                                     ('R', 128, 2, 1)]))
        self.assertEqual([e['cycle'] for e in result['events']], [0xffffffff, 0, 1])
        self.assertEqual(len(result['events']), 3)

    def test_every_write_is_kept(self):
        result = TRACE.decode(frame([('W', 0x630001, 0xf3, 1, i) for i in range(4)]))
        self.assertEqual(result['writes'], 4)
        self.assertEqual(len(result['events']), 4)

    def test_full_counts_after_event_prefix(self):
        result = TRACE.decode(frame([('R', i & 1, 1, i) for i in range(140)]))
        self.assertEqual(result['reads'], 140)
        self.assertEqual(result['dropped'], 12)
        self.assertTrue(result['eventPrefixTruncated'])

    def test_repeats_do_not_consume_event_quota(self):
        result = TRACE.decode(frame([('R', 5, 1, i) for i in range(1000)]))
        self.assertEqual(len(result['events']), 1)
        self.assertEqual(result['repeatedReads'], 999)
        self.assertFalse(result['eventPrefixTruncated'])

    def test_all_rf_write_registers_admitted(self):
        result = TRACE.decode(frame([('W', 0x620100 | i, i, 1, i) for i in range(256)]))
        self.assertEqual(result['writes'], 256)
        self.assertEqual(result['dropped'], 128)

    def test_required_completion_and_unique_metadata(self):
        raw = frame([('R', 5, 1, 0)])
        for bad in (raw[:-1], raw.replace(b'ESP8266_RFPLL_ORDER_COMPLETE\n', b''),
                    raw+raw, raw.replace(b'ORDER_EVENT', b'ORDER_UNKNOWN')):
            with self.assertRaises(ValueError):
                TRACE.decode(bad)

    def test_schema_bounds_saturation_invalid_phase(self):
        for old, new in ((b'schema=1', b'schema=2'), (b'limit=128', b'limit=129'),
                         (b'operations=0', b'operations=4294967296'),
                         (b'invalid_phase=0', b'invalid_phase=1'),
                         (b'saturated=0', b'saturated=1')):
            with self.assertRaises(ValueError):
                TRACE.decode(frame().replace(old, new, 1))

    def test_counter_and_prefix_corruption(self):
        raw = frame([('R', 5, 1, 0)])
        for old, new in ((b'reads=1', b'reads=0'), (b'writes=0', b'writes=1'),
                         (b'repeated=0', b'repeated=1'), (b'dropped=0', b'dropped=1'),
                         (b'stored=1', b'stored=0')):
            with self.assertRaises(ValueError):
                TRACE.decode(raw.replace(old, new, 1))

    def test_targets_kind_phase_and_sequence_corruption(self):
        raw = frame([('R', 5, 1, 0)])
        for old, new in ((b'key=620107', b'key=620105'), (b'kind=0', b'kind=1'),
                         (b'phase=1', b'phase=8'), (b'seq=0', b'seq=1'),
                         (b'operation=1', b'operation=0')):
            with self.assertRaises(ValueError):
                TRACE.decode(raw.replace(old, new, 1))

    def test_compression_cannot_hide_first_read_after_write(self):
        raw = frame([('W', 0x630001, 0xf3, 1, 0), ('R', 5, 1, 1), ('R', 5, 1, 2)])
        with self.assertRaises(ValueError):
            TRACE.decode(raw.replace(b'operation=2', b'operation=3'))

    def test_redundant_read_event_and_trailing_write_gap_fail(self):
        raw = frame([('R', 5, 1, 0), ('R', 6, 1, 1)])
        with self.assertRaises(ValueError):
            TRACE.decode(raw.replace(b'value=06', b'value=05'))
        raw = frame([('W', 0x630001, 0xf3, 1, 0)])
        with self.assertRaises(ValueError):
            TRACE.decode(raw.replace(b'operations=1 reads=0', b'operations=2 reads=1').replace(b'repeated=0', b'repeated=1'))

    def test_complete_read_write_reconstruction(self):
        raw = frame([('R', 5, 1, 0), ('R', 5, 1, 1)])
        with self.assertRaises(ValueError):
            TRACE.decode(raw.replace(b'reads=2 writes=0', b'reads=1 writes=1'))

    def test_old_prefixes_are_ignored(self):
        result = TRACE.decode(b'ESP8266_I2C_COMPLETE\nESP8266_RFPLL_STATUS_COMPLETE\n'+frame())
        self.assertTrue(result['complete'])

    def test_type_and_input_bound(self):
        for bad in ('text', b'x'*262145):
            with self.assertRaises(ValueError):
                TRACE.decode(bad)


if __name__ == '__main__':
    unittest.main()
