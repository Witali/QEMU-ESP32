#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure UART timing/acceptance tests; no QEMU, compiler or device is started."""

from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from test_esp8266_sdk_hello import (
    apply_restart_trace, apply_uart_timing, assess_uart_timing,
)
from trace_esp8266_rom_boot import LifecycleStream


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


ROM_ENTRY = "Trace 0: 0x1234 [00000000/0000000040000080/00000000/00000200]"


def restart_fixture():
    uart, log = fixture()
    uart += b"Hello world!\n"
    log = (ROM_ENTRY + "\n" + log + "\n" + ROM_ENTRY + "\n" +
           "esp8266.uart: diagnostic line tx-only=0 virtual-ns=11000500200")
    result = dict(romEntryTraceEnabled=True, qmpLifecycleCollected=True,
                  qmpLifecycleEvents=["RESUME", "STOP"], noPanicText=True,
                  guestApplicationResetVerified=False, diagnosticCollected=True,
                  qmpQuit=True, exitCode=0)
    return result, uart, log


class RestartProof(unittest.TestCase):
    def test_rom_reentry_proves_restart_without_a_counter_reset(self):
        result, uart, log = restart_fixture()
        apply_restart_trace(result, uart, log)
        apply_uart_timing(result, uart, log)
        self.assertFalse(result["counterEpochResetVerified"])
        self.assertTrue(result["guestApplicationResetVerified"])
        self.assertTrue(result["sdkHelloCyclePassed"])

    def test_greeting_or_two_early_rom_entries_do_not_prove_restart(self):
        for placement in ("missing", "early"):
            result, uart, log = restart_fixture()
            head, tail = log.rsplit(ROM_ENTRY, 1)
            changed = head + tail
            if placement == "early":
                changed = ROM_ENTRY + "\n" + changed
            apply_restart_trace(result, uart, changed)
            self.assertFalse(result["guestApplicationResetVerified"])

    def test_missing_cold_entry_or_wrong_warm_address_rejected(self):
        for cold in (False, True):
            result, uart, log = restart_fixture()
            if cold:
                head, tail = log.rsplit(ROM_ENTRY, 1)
                log = head + ROM_ENTRY.replace("40000080", "40000084") + tail
            else:
                log = log.replace(ROM_ENTRY + "\n", "", 1)
            apply_restart_trace(result, uart, log)
            self.assertFalse(result["guestApplicationResetVerified"])

    def test_watchdog_host_reset_or_panic_event_cannot_pass(self):
        for event in ("WATCHDOG", "RESET", "GUEST_PANICKED"):
            result, uart, log = restart_fixture()
            result["qmpLifecycleEvents"].append(event)
            apply_restart_trace(result, uart, log)
            self.assertFalse(result["guestApplicationResetVerified"])

    def test_missing_trace_or_event_capture_rejected(self):
        for key in ("romEntryTraceEnabled", "qmpLifecycleCollected"):
            result, uart, log = restart_fixture()
            result[key] = False
            apply_restart_trace(result, uart, log)
            self.assertFalse(result["guestApplicationResetVerified"])

    def test_missing_or_malformed_lifecycle_list_rejected(self):
        for events in (None, "WATCHDOG", [None]):
            result, uart, log = restart_fixture()
            result["qmpLifecycleEvents"] = events
            apply_restart_trace(result, uart, log)
            self.assertFalse(result["guestApplicationResetVerified"])

    def test_panic_invalid_mmio_or_invalid_uart_join_rejected(self):
        for fault in ("panic", "mmio", "join"):
            result, uart, log = restart_fixture()
            if fault == "panic":
                result["noPanicText"] = False
            elif fault == "mmio":
                log += "\nInvalid read at addr 0x3FF00018, size 4"
            else:
                log = log.rsplit("\n", 1)[0]
            apply_restart_trace(result, uart, log)
            self.assertFalse(result["guestApplicationResetVerified"])

    def test_event_wrapper_observes_events_without_consuming_responses(self):
        from io import BytesIO
        events = []
        raw = BytesIO(b'{"event":"WATCHDOG"}\n{"return":{}}\n')
        stream = LifecycleStream(raw, events)
        first = stream.readline()
        second = stream.readline()
        self.assertEqual(first, b'{"event":"WATCHDOG"}\n')
        self.assertEqual(second, b'{"return":{}}\n')
        self.assertEqual(events, ["WATCHDOG"])


if __name__ == "__main__":
    unittest.main()
