#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure UART timing/acceptance tests; no QEMU, compiler or device is started."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from test_esp8266_sdk_hello import apply_uart_timing, assess_uart_timing


def fixture(intervals=None, crlf=False):
    intervals = [1_000_000_000] * 11 if intervals is None else intervals
    lines = [b"SDK boot", b"Hello world!"]
    lines += [f"Restarting in {i} seconds...".encode() for i in range(10, -1, -1)]
    lines += [b"Restarting now."]
    times = [0, 100, 200]
    for interval in intervals:
        times.append(times[-1] + interval)
    separator = b"\r\n" if crlf else b"\n"
    uart = separator.join(lines) + separator
    log = "\n".join(f"esp8266.uart: diagnostic line tx-only=0 virtual-ns={t}" for t in times)
    return uart, log


class UartTiming(unittest.TestCase):
    def test_complete_cycle_lf_and_crlf(self):
        for crlf in (False, True):
            with self.subTest(crlf=crlf):
                result = assess_uart_timing(*fixture(crlf=crlf))
                self.assertTrue(result["uartTimestampJoinValid"])
                self.assertTrue(result["delayTimingVerified"])
                self.assertEqual(len(result["delayIntervals"]), 11)

    def test_two_percent_edges_and_one_ns_outside(self):
        for ns, expected in ((980_000_000, True), (1_020_000_000, True),
                             (979_999_999, False), (1_020_000_001, False)):
            with self.subTest(ns=ns):
                result = assess_uart_timing(*fixture([ns] + [1_000_000_000] * 10))
                self.assertEqual(result["delayTimingVerified"], expected)

    def test_host_sleep_sized_error_rejected(self):
        result = assess_uart_timing(*fixture([1_068_000_000] * 11))
        self.assertFalse(result["delayTimingVerified"])

    def test_missing_or_extra_timestamp_cannot_pass(self):
        uart, log = fixture()
        for changed in (log.rsplit("\n", 1)[0], log + "\n" + log.splitlines()[-1]):
            with self.subTest(changed=changed):
                result = assess_uart_timing(uart, changed)
                self.assertFalse(result["uartTimestampJoinValid"])
                self.assertFalse(result["delayTimingVerified"])

    def test_backward_virtual_clock_rejected(self):
        uart, log = fixture()
        lines = log.splitlines()
        lines[5] = "esp8266.uart: diagnostic line tx-only=0 virtual-ns=0"
        self.assertFalse(assess_uart_timing(uart, "\n".join(lines))["delayTimingVerified"])

    def test_partial_final_line_and_other_uart_do_not_change_join(self):
        uart, log = fixture()
        result = assess_uart_timing(uart + b"unfinished", log +
            "\nesp8266.uart: diagnostic line tx-only=1 virtual-ns=0")
        self.assertTrue(result["delayTimingVerified"])

    def test_missing_or_reordered_countdown_rejected(self):
        uart, log = fixture()
        for changed in (uart.replace(b"Restarting in 4 seconds...", b"missing"),
                        uart.replace(b"Restarting in 4 seconds...", b"Restarting in 5 seconds...")):
            with self.subTest(changed=changed):
                self.assertFalse(assess_uart_timing(changed, log)["delayTimingVerified"])

    def test_empty_or_untimestamped_data_cannot_pass(self):
        for uart, log in ((b"", ""), (fixture()[0], "")):
            self.assertFalse(assess_uart_timing(uart, log)["delayTimingVerified"])

    def test_timing_pass_alone_cannot_accept_sdk_reset(self):
        result = dict(diagnosticCollected=True, qmpQuit=True, exitCode=0,
                      guestApplicationResetVerified=False, noPanicText=True,
                      delayIntervals=[{"old": True}], timingToleranceUs=100000,
                      delayTimingVerified=False)
        apply_uart_timing(result, *fixture())
        self.assertTrue(result["delayTimingVerified"])
        self.assertFalse(result["sdkHelloCyclePassed"])
        self.assertEqual(result["counterPollDelayIntervals"], [{"old": True}])
        self.assertEqual(result["counterPollTimingToleranceUs"], 100000)

    def test_full_acceptance_requires_reset_no_panic_and_clean_collection(self):
        base = dict(diagnosticCollected=True, qmpQuit=True, exitCode=0,
                    guestApplicationResetVerified=True, noPanicText=True)
        for key in (None, "diagnosticCollected", "qmpQuit",
                    "guestApplicationResetVerified", "noPanicText", "exitCode"):
            with self.subTest(key=key):
                result = dict(base)
                if key:
                    result[key] = 1 if key == "exitCode" else False
                apply_uart_timing(result, *fixture())
                self.assertEqual(result["sdkHelloCyclePassed"], key is None)


if __name__ == "__main__":
    unittest.main()
