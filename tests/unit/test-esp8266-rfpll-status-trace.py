"""Synthetic decoder controls; never open a board or a physical capture."""
from pathlib import Path
import importlib.util
import unittest

ROOT = Path(__file__).resolve().parents[2]


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


TRACE = load('rfpll_status', ROOT/'tools/esp8266_rfpll_status_trace.py')
OLD = load('old_i2c', ROOT/'tools/esp8266_i2c_trace.py')


def frame(samples=()):
    groups = [[s for s in samples if s[0] == i] for i in range(8)]
    events = [(i+1, p, value, cycle) for i, (p, value, cycle) in enumerate(samples)
              if i == 0 or samples[i-1][:2] != (p, value)]
    rows = [f'ESP8266_RFPLL_STATUS_META schema=1 reads={len(samples)} phases=8 change_limit=64 changes={min(64,len(events))} dropped={max(0,len(events)-64)} invalid_phase=0 saturated=0']
    for index, values in enumerate(groups):
        changes = sum(a[1] != b[1] for a, b in zip(values, values[1:]))
        true = sum(bool(s[1] & 128) for s in values)
        first, last = (values[0][1], values[-1][1]) if values else (0, 0)
        c0, c1 = (values[0][2], values[-1][2]) if values else (0, 0)
        rows.append(f'ESP8266_RFPLL_STATUS_PHASE index={index} reads={len(values)} false={len(values)-true} true={true} first={first:02x} last={last:02x} c0={c0:08x} c1={c1:08x} value_changes={changes}')
    for index, (ordinal, phase, value, cycle) in enumerate(events[:64]):
        rows.append(f'ESP8266_RFPLL_STATUS_CHANGE seq={index} read={ordinal} phase={phase} value={value:02x} cycle={cycle:08x}')
    return ('\n'.join(rows)+'\nESP8266_RFPLL_STATUS_COMPLETE\n').encode()


class StatusTraceControls(unittest.TestCase):
    def test_empty_complete(self):
        result = TRACE.decode(frame())
        self.assertEqual(result['reads'], 0)
        self.assertFalse(result['hardwareDefaultsResetLatencyOrCalibrationQualified'])

    def test_predicate_and_wrapping_cycles_are_observations(self):
        result = TRACE.decode(frame([(1, 0, 0xffffffff), (1, 128, 0), (1, 129, 1), (1, 129, 2)]))
        self.assertEqual(result['phases'][1]['predicateTrue'], 3)
        self.assertEqual(result['phases'][1]['valueChanges'], 2)
        self.assertEqual(result['phases'][1]['firstCycle'], 0xffffffff)
        self.assertEqual(result['phases'][1]['lastCycle'], 2)

    def test_phase_interleaving(self):
        result = TRACE.decode(frame([(1, 128, 1), (2, 128, 2), (1, 128, 3)]))
        self.assertEqual(len(result['changes']), 3)
        self.assertEqual(result['phases'][1]['valueChanges'], 0)

    def test_full_counts_continue_beyond_old_quota(self):
        result = TRACE.decode(frame([(1, 128, i) for i in range(1000)]))
        self.assertEqual(result['reads'], 1000)
        self.assertEqual(len(result['changes']), 1)
        self.assertFalse(result['changePrefixTruncated'])

    def test_change_prefix_drop_preserves_full_phase_counts(self):
        result = TRACE.decode(frame([(1, (i & 1)*128, i) for i in range(70)]))
        self.assertEqual(result['droppedChanges'], 6)
        self.assertEqual(result['phases'][1]['last'], 128)
        self.assertEqual(result['phases'][1]['valueChanges'], 69)

    def test_complete_framing_required(self):
        raw = frame([(1, 128, 1)])
        for bad in (raw[:-1], raw.replace(b'ESP8266_RFPLL_STATUS_COMPLETE\n', b''),
                    raw+b'ESP8266_RFPLL_STATUS_COMPLETE\n'):
            with self.assertRaises(ValueError):
                TRACE.decode(bad)

    def test_phase_order_duplicates_and_unknown_lines_fail(self):
        raw = frame([(1, 128, 1)])
        for bad in (raw.replace(b'PHASE index=2', b'PHASE index=1'),
                    raw.replace(b'PHASE index=7', b'UNKNOWN index=7'),
                    raw.replace(b'CHANGE seq=0 read=1 phase=1', b'CHANGE seq=0 read=1 phase=8')):
            with self.assertRaises(ValueError):
                TRACE.decode(bad)

    def test_counter_and_run_corruption_fails(self):
        raw = frame([(1, 0, 1), (1, 128, 2)])
        for bad in (raw.replace(b'reads=2 false=1 true=1', b'reads=2 false=0 true=2'),
                    raw.replace(b'value_changes=1', b'value_changes=0'),
                    raw.replace(b'reads=2 phases=', b'reads=3 phases='),
                    raw.replace(b'read=2 phase=', b'read=1 phase=')):
            with self.assertRaises(ValueError):
                TRACE.decode(bad)

    def test_saturation_invalid_phase_and_limits_fail(self):
        for old, new in ((b'saturated=0', b'saturated=1'), (b'invalid_phase=0', b'invalid_phase=1'),
                         (b'change_limit=64', b'change_limit=65'), (b'schema=1', b'schema=2'),
                         (b'reads=0 phases=', b'reads=4294967296 phases=')):
            with self.assertRaises(ValueError):
                TRACE.decode(frame().replace(old, new, 1))

    def test_first_cycle_byte_and_redundant_event_fail(self):
        raw = frame([(1, 0, 1), (1, 128, 2)])
        for bad in (raw.replace(b'value=00 cycle=00000001', b'value=01 cycle=00000001'),
                    raw.replace(b'value=00 cycle=00000001', b'value=00 cycle=00000002'),
                    raw.replace(b'value=80 cycle=00000002', b'value=00 cycle=00000002')):
            with self.assertRaises(ValueError):
                TRACE.decode(bad)

    def test_change_drop_must_be_an_actual_prefix(self):
        raw = frame([(1, 128, 1)])
        with self.assertRaises(ValueError):
            TRACE.decode(raw.replace(b'dropped=0', b'dropped=1'))

    def test_original_i2c_frame_remains_independent(self):
        old = [b'ESP8266_I2C_META schema=1 records=0 limit=176 per_key_kind=8']
        for key in range(11):
            for kind in range(2):
                old.append(f'ESP8266_I2C_COUNTS key={key} kind={kind} stored=0 dropped=0'.encode())
        data = b'\n'.join(old)+b'\nESP8266_I2C_COMPLETE\n'+frame([(1, 128, 1)])
        self.assertTrue(OLD.decode(data)['complete'])
        self.assertTrue(TRACE.decode(data)['complete'])

    def test_input_bound_and_type(self):
        for bad in ('text', b'x'*262145):
            with self.assertRaises(ValueError):
                TRACE.decode(bad)


if __name__ == '__main__':
    unittest.main()
