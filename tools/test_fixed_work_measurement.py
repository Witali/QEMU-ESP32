"""Independent numeric controls for the fixed-work measurement/oracle."""
import unittest
from run_fixed_work_fixture import fit_clock, lcg_result


class MeasurementControls(unittest.TestCase):
    def test_jump_oracle_against_naive_updates(self):
        for n in (0, 1, 2, 7, 31, 1024, 4096):
            for seed in (0, 0x12345678, 0xffffffff):
                expected = seed
                for _ in range(3*n):
                    expected = (expected*1664525+1013904223) & 0xffffffff
                self.assertEqual(lcg_result(n, seed), expected)

    def test_clock_fit_units_and_offset(self):
        rows = [{'receive_ns': 9000000000000+i*1000000000,
                 'us1': 7123000+i*1001000} for i in range(8)]
        result = fit_clock(rows)
        self.assertAlmostEqual(result['guest_seconds_per_host_second'], 1.001, places=10)
        self.assertLess(result['max_receipt_fit_residual_ms'], 1e-8)

    def test_constant_receipt_latency_changes_offset_only(self):
        rows = [{'receive_ns': 7000000000+i*2000000000,
                 'us1': 300000+i*2000000} for i in range(8)]
        delayed = [{**r, 'receive_ns': r['receive_ns']+3000000} for r in rows]
        self.assertAlmostEqual(fit_clock(rows)['guest_seconds_per_host_second'],
                               fit_clock(delayed)['guest_seconds_per_host_second'])


if __name__ == '__main__':
    unittest.main()
