"""Synthetic protocol controls; never reads a device or captured board data."""
from pathlib import Path
import importlib.util
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location('i2c_trace', ROOT / 'tools/esp8266_i2c_trace.py')
TRACE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(TRACE)


def frame(kind=0, dropped=0, count=1):
    rows = [f'ESP8266_I2C_META schema=1 records={count} limit=176 per_key_kind=8']
    for i in range(count):
        rows.append(f'ESP8266_I2C seq={i} kind={kind} key=630000 in=00 out=00 c0=ffffffff c1=00000001 phase=3 complete=1')
    for key in range(11):
        for op in range(2):
            rows.append(f'ESP8266_I2C_COUNTS key={key} kind={op} stored={count if key == 0 and op == kind else 0} dropped={dropped if key == 0 and op == kind else 0}')
    return ('\n'.join(rows) + '\nESP8266_I2C_COMPLETE\n').encode()


class TraceControls(unittest.TestCase):
    def test_wrapping_cycles_not_time(self):
        result = TRACE.decode(frame())
        self.assertEqual(result['records'][0]['cyclesBefore'], 0xffffffff)
        self.assertEqual(result['records'][0]['cyclesAfter'], 1)
        self.assertFalse(result['hardwareDefaultsOrRfCalibrationQualified'])

    def test_write_has_no_readback(self):
        self.assertEqual(TRACE.decode(frame(1))['records'][0]['kind'], 1)
        with self.assertRaises(ValueError):
            TRACE.decode(frame(1).replace(b'out=00', b'out=01'))

    def test_explicit_prefix_truncation(self):
        self.assertTrue(TRACE.decode(frame(dropped=9))['truncated'])

    def test_empty_complete(self):
        self.assertEqual(TRACE.decode(frame(count=0))['records'], [])

    def test_incomplete_rejected(self):
        for value in (frame().replace(b'complete=1', b'complete=0'), frame()[:-1],
                      frame().replace(b'ESP8266_I2C_COMPLETE\n', b'')):
            with self.subTest(value=value[:70]), self.assertRaises(ValueError):
                TRACE.decode(value)

    def test_order_and_duplicate_rejected(self):
        for value in (frame() + b'ESP8266_I2C_COMPLETE\n',
                      frame().replace(b'seq=0', b'seq=1'),
                      frame().replace(b'ESP8266_I2C_META', b'ESP8266_I2C_UNKNOWN')):
            with self.subTest(value=value[:70]), self.assertRaises(ValueError):
                TRACE.decode(value)

    def test_target_and_count_corruption(self):
        for value in (frame().replace(b'key=630000', b'key=620000'),
                      frame().replace(b'stored=1', b'stored=2'),
                      frame().replace(b'dropped=0', b'dropped=4294967296', 1)):
            with self.subTest(value=value[:70]), self.assertRaises(ValueError):
                TRACE.decode(value)

    def test_quota_and_schema(self):
        for value in (frame(count=9), frame().replace(b'limit=176', b'limit=192'),
                      frame().replace(b'per_key_kind=8', b'per_key_kind=9')):
            with self.subTest(value=value[:70]), self.assertRaises(ValueError):
                TRACE.decode(value)

    def test_uart_noise_and_missing_count(self):
        self.assertTrue(TRACE.decode(b'boot noise\r\n' + frame())['complete'])
        with self.assertRaises(ValueError):
            TRACE.decode(frame().replace(b'ESP8266_I2C_COUNTS key=10 kind=1 stored=0 dropped=0\n', b''))


if __name__ == '__main__':
    unittest.main()
