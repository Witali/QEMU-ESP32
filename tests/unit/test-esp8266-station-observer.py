#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure saved-prefix/negative-verdict controls; never start QEMU."""

import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import test_esp8266_sdk_station as station

PANIC = ("Guru Meditation Error: synthetic unit fixture\n"
         "PC : 0x40104bc8\nBacktrace: 0x40104bc8:0x3ffebc90\n")


class StationObserverTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.uart = self.root / "uart.bin"
        self.observer = station.PanicObserver(self.uart)

    def tearDown(self):
        self.temporary.cleanup()

    def test_missing_and_banner_are_not_panic(self):
        self.assertFalse(self.observer.poll(None))
        self.uart.write_text("ESP_WIFI_MODE_STA\n")
        self.assertFalse(self.observer.poll(None))

    def test_require_complete_backtrace_line(self):
        self.uart.write_text(PANIC.rstrip("\n"))
        self.assertFalse(self.observer.poll(None))
        self.uart.write_text(PANIC)
        self.assertTrue(self.observer.poll(None))

    def test_backtrace_must_follow_panic(self):
        self.uart.write_text("Backtrace: old\nGuru Meditation Error:\n")
        self.assertFalse(self.observer.poll(None))

    def test_prefix_bound_is_always_on(self):
        self.uart.write_bytes(b"x" * 17)
        with patch.object(station, "MAX_PREFIX_BYTES", 16):
            with self.assertRaises(RuntimeError):
                self.observer.poll(None)

    def run_fake_trace(self, text="", changes=None, failure=False, name="result"):
        def fake_trace(qemu, rom, flash, out, seconds, result, *args, **kwargs):
            result.update(diagnosticCollected=True, qmpQuit=True, eof=True,
                          exitCode=0, controllerErrors=0, tracePhase="complete")
            (out / "uart.bin").write_text(text)
            (out / "mmio.log").write_text("")
            result.update(changes or {})
            if failure:
                result["traceFailure"] = dict(phase="stop", exception="RuntimeError")
                raise RuntimeError("QMP event limit")

        with patch.object(station, "trace", fake_trace):
            return station.diagnose(Path("qemu"), Path("rom"), Path("flash"),
                                    self.root / name)

    def test_clean_diagnostic_does_not_qualify_network(self):
        result = self.run_fake_trace("ESP_WIFI_MODE_STA\nwifi_init_sta finished.\n")
        self.assertTrue(result["diagnosticPassed"])
        self.assertTrue(result["stationInitFinished"])
        self.assertFalse(result["associationQualified"])
        self.assertFalse(result["dhcpQualified"])
        self.assertFalse(result["packetExchangeQualified"])

    def test_clean_panic_prefix_is_diagnostic_only(self):
        result = self.run_fake_trace(PANIC)
        self.assertTrue(result["diagnosticPassed"])
        self.assertTrue(result["completePanicPrefixObserved"])
        self.assertEqual(result["firstPanicPC"], "0x40104bc8")
        self.assertFalse(result["stationInitFinished"])

    def test_qmp_failure_keeps_legacy_counter_truthful(self):
        result = self.run_fake_trace(PANIC,
            dict(diagnosticCollected=False, qmpQuit=False, exitCode=1), True)
        self.assertFalse(result["diagnosticPassed"])
        self.assertEqual(result["controllerErrors"], 0)
        self.assertEqual(result["diagnosticFailure"],
                         dict(phase="stop", exception="RuntimeError"))
        saved = json.loads((self.root / "result/station-report.json").read_bytes())
        self.assertEqual(saved["diagnosticFailure"], result["diagnosticFailure"])

    def test_every_collection_gate_remains_required(self):
        for index, (field, value) in enumerate((
                ("diagnosticCollected", False), ("qmpQuit", False),
                ("eof", False), ("exitCode", 1), ("controllerErrors", 1))):
            with self.subTest(field=field):
                result = self.run_fake_trace(changes={field: value},
                                             name="gate-" + str(index))
                self.assertFalse(result["diagnosticPassed"])


if __name__ == "__main__":
    unittest.main()
