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

    def run_fake_trace(self, text="", changes=None, failure=False, name="result",
                       sample=None, ant=False, rf=False, rf_word=None,
                       pbus=False, pbus_word=None, rf_field=False, rf_field_word=None,
                       mac=False, mac_word=None, control=False, control_word=None,
                       transfer=False, read_words=None, host1=False,
                       rx=False, rx_control=None, rx_toggle=None):
        def fake_trace(qemu, rom, flash, out, seconds, result, *args, **kwargs):
            result.update(diagnosticCollected=True, qmpQuit=True, eof=True,
                          exitCode=0, controllerErrors=0, tracePhase="complete")
            result["forwardedSample"] = kwargs.get("sdk_bb_sample")
            result["forwardedAntApprox"] = kwargs.get("ant_init_approx")
            result["forwardedRfWordApprox"] = kwargs.get("rf_init_word_approx")
            result["forwardedRfInitialWord"] = kwargs.get("sdk_rf_init_word")
            result["forwardedPbusApprox"] = kwargs.get("pbus_word_approx")
            result["forwardedPbusWord"] = kwargs.get("sdk_pbus_word")
            result["forwardedRfFieldApprox"] = kwargs.get("rf_init_field_approx")
            result["forwardedRfFieldWord"] = kwargs.get("sdk_rf_init_field_word")
            result["forwardedMacApprox"] = kwargs.get("mac_phy_control_approx")
            result["forwardedMacWord"] = kwargs.get("sdk_mac_phy_control")
            result["forwardedControlApprox"] = kwargs.get("pbus_control_approx")
            result["forwardedControlWord"] = kwargs.get("sdk_pbus_control")
            result["forwardedTransferApprox"] = kwargs.get("pbus_transfer_approx")
            result["forwardedReadWords"] = kwargs.get("sdk_pbus_read_words")
            result["forwardedRfHost1Approx"] = kwargs.get("rf_i2c_host1_approx")
            result["forwardedDigRxApprox"] = kwargs.get("dig_rx_control_approx")
            result["forwardedDigRxControl"] = kwargs.get("sdk_dig_rx_control")
            result["forwardedDigRxToggle"] = kwargs.get("sdk_dig_rx_toggle")
            (out / "uart.bin").write_text(text)
            (out / "mmio.log").write_text("")
            result.update(changes or {})
            if failure:
                result["traceFailure"] = dict(phase="stop", exception="RuntimeError")
                raise RuntimeError("QMP event limit")

        with patch.object(station, "trace", fake_trace):
            return station.diagnose(Path("qemu"), Path("rom"), Path("flash"),
                                    self.root / name, sdk_bb_sample=sample,
                                    ant_init_approx=ant, rf_init_word_approx=rf,
                                    sdk_rf_init_word=rf_word,
                                    pbus_word_approx=pbus, sdk_pbus_word=pbus_word,
                                    rf_init_field_approx=rf_field,
                                    sdk_rf_init_field_word=rf_field_word,
                                    mac_phy_control_approx=mac, sdk_mac_phy_control=mac_word,
                                    pbus_control_approx=control, sdk_pbus_control=control_word,
                                    pbus_transfer_approx=transfer, sdk_pbus_read_words=read_words,
                                    rf_i2c_host1_approx=host1,
                                    dig_rx_control_approx=rx,
                                    sdk_dig_rx_control=rx_control,
                                    sdk_dig_rx_toggle=rx_toggle)

    def test_dig_rx_is_explicit_and_not_physical_or_network_acceptance(self):
        ordinary = self.run_fake_trace(name="rx-off")
        self.assertFalse(ordinary["forwardedDigRxApprox"])
        self.assertIsNone(ordinary["forwardedDigRxControl"])
        self.assertIsNone(ordinary["forwardedDigRxToggle"])
        supplied = self.run_fake_trace(PANIC, name="rx-on", rx=True,
                                       rx_control=0xa52b4567, rx_toggle=0xb61234f0)
        self.assertTrue(supplied["forwardedDigRxApprox"])
        self.assertEqual(supplied["forwardedDigRxControl"], 0xa52b4567)
        self.assertEqual(supplied["forwardedDigRxToggle"], 0xb61234f0)
        self.assertTrue(supplied["experimentalDigRxControlApprox"])
        self.assertFalse(supplied["physicalDigRxBehaviorQualified"])
        self.assertFalse(supplied["associationQualified"])
        self.assertFalse(supplied["packetExchangeQualified"])

    def test_dig_rx_invalid_options_are_rejected_before_io(self):
        invalid = [(value, None, None) for value in (None, 0, 1, "on")]
        invalid += [(True, None, 0), (True, 0, None), (False, 0, 0)]
        for value in (True, -1, 1 << 32, "0", 0.0):
            invalid += [(True, value, 0), (True, 0, value)]
        for index, (enabled, control, toggle) in enumerate(invalid):
            with self.subTest(index=index), patch.object(station, "trace") as call:
                out = self.root / ("invalid-rx-" + str(index))
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path("qemu"), Path("rom"), Path("flash"), out,
                                     dig_rx_control_approx=enabled,
                                     sdk_dig_rx_control=control, sdk_dig_rx_toggle=toggle)
                call.assert_not_called()
                self.assertFalse(out.exists())
            with patch("trace_esp8266_rom_boot.socket.socket") as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"), self.root,
                                  1, {}, dig_rx_control_approx=enabled,
                                  sdk_dig_rx_control=control, sdk_dig_rx_toggle=toggle)
                connection.assert_not_called()

    def test_real_trace_dig_rx_argv_is_opt_in(self):
        for enabled in (False, True):
            with self.subTest(enabled=enabled), \
                 patch("trace_esp8266_rom_boot.socket.socket") as connection, \
                 patch("trace_esp8266_rom_boot.StoppedQTest",
                       side_effect=RuntimeError("synthetic-launch-boundary")) as launch:
                connection.return_value.__enter__.return_value.getsockname.return_value = ("127.0.0.1", 1)
                with self.assertRaisesRegex(RuntimeError, "synthetic-launch-boundary"):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"), self.root,
                                  1, {}, dig_rx_control_approx=enabled,
                                  sdk_dig_rx_control=0xa52b4567 if enabled else None,
                                  sdk_dig_rx_toggle=0xb61234f0 if enabled else None)
                launch.assert_called_once()
                argv = launch.call_args.args[0]
                expected = ["dig-rx-control-approx,value=on",
                            "sdk-dig-rx-control,value=2771076455",
                            "sdk-dig-rx-toggle,value=3054646512"]
                for suffix in expected:
                    self.assertEqual(argv.count("driver=esp8266.phy-config,property=" + suffix),
                                     int(enabled))

    def test_rf_host1_is_explicit_and_not_physical_or_network_acceptance(self):
        ordinary = self.run_fake_trace(name="host1-off")
        self.assertFalse(ordinary["forwardedRfHost1Approx"])
        supplied = self.run_fake_trace(PANIC, name="host1-on", host1=True)
        self.assertTrue(supplied["forwardedRfHost1Approx"])
        self.assertTrue(supplied["experimentalRfI2cHost1Approx"])
        self.assertFalse(supplied["physicalRfI2cHost1Qualified"])
        self.assertFalse(supplied["rfI2cHost1TimingQualified"])
        self.assertFalse(supplied["associationQualified"])
        self.assertFalse(supplied["packetExchangeQualified"])

    def test_rf_host1_invalid_arguments_rejected_before_io(self):
        for index, value in enumerate((None, 0, 1, "on")):
            out = self.root / ("bad-host1-" + str(index))
            with self.subTest(value=value), patch.object(station, "trace") as call:
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path("qemu"), Path("rom"), Path("flash"), out,
                                     rf_i2c_host1_approx=value)
                call.assert_not_called()
                self.assertFalse(out.exists())
            with patch("trace_esp8266_rom_boot.socket.socket") as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"), self.root,
                                  1, {}, rf_i2c_host1_approx=value)
                connection.assert_not_called()
        with patch("trace_esp8266_rom_boot.socket.socket") as connection:
            with self.assertRaisesRegex(RuntimeError, "requires explicit RTC"):
                station.trace(Path("qemu"), Path("rom"), Path("flash"), self.root,
                              1, {}, rf_i2c_host1_approx=True)
            connection.assert_not_called()

    def test_real_trace_rf_host1_argv_is_opt_in(self):
        for enabled in (False, True):
            with self.subTest(enabled=enabled), \
                 patch("trace_esp8266_rom_boot.socket.socket") as connection, \
                 patch("trace_esp8266_rom_boot.StoppedQTest",
                       side_effect=RuntimeError("synthetic-launch-boundary")) as launch:
                listener = connection.return_value.__enter__.return_value
                listener.getsockname.return_value = ("127.0.0.1", 1)
                with self.assertRaisesRegex(RuntimeError, "synthetic-launch-boundary"):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"), self.root,
                                  1, {}, rtc_power_approx=True, rf_i2c_host1_approx=enabled)
                launch.assert_called_once()
                argv = launch.call_args.args[0]
                self.assertEqual(argv.count("driver=esp8266.sar,property=rf-i2c-host1-approx,value=on"),
                                 int(enabled))

    def test_transfer_profile_is_explicit_and_not_network_acceptance(self):
        ordinary = self.run_fake_trace(name="ordinary-transfer")
        self.assertFalse(ordinary["forwardedTransferApprox"])
        words = [0, 1, 2, 3, 0xffffffff]
        supplied = self.run_fake_trace(PANIC, name="transfer", transfer=True,
                                       control=True, pbus=True, read_words=words)
        self.assertTrue(supplied["forwardedTransferApprox"])
        self.assertEqual(supplied["forwardedReadWords"], words)
        self.assertEqual(supplied["sdkPbusReadWords"], words)
        self.assertTrue(supplied["pbusWindowMirroringAssumed"])
        self.assertFalse(supplied["physicalPbusTransferQualified"])
        self.assertFalse(supplied["pbusTransferTimingQualified"])
        self.assertFalse(supplied["associationQualified"])
        seed_only = self.run_fake_trace(name="transfer-seed", read_words=words)
        self.assertFalse(seed_only["forwardedTransferApprox"])

    def test_transfer_arguments_rejected_before_io(self):
        cases = [dict(pbus_transfer_approx=value) for value in (None, 0, 1, "on")]
        cases += [dict(sdk_pbus_read_words=value) for value in
                  ([], [0] * 4, [0] * 6, [0, 0, 0, 0, -1],
                   [0, 0, 0, 0, 0x100000000], [False] * 5, "0,0,0,0,0")]
        cases += [dict(pbus_transfer_approx=True),
                  dict(pbus_transfer_approx=True, pbus_control_approx=True),
                  dict(pbus_transfer_approx=True, pbus_control_approx=True,
                       pbus_word_approx=True, sdk_pbus_word=0x80000000),
                  dict(pbus_transfer_approx=True, pbus_control_approx=True,
                       pbus_word_approx=True, sdk_pbus_control=2),
                  dict(pbus_transfer_approx=True, pbus_control_approx=True,
                       pbus_word_approx=True, sdk_pbus_control=0x10000)]
        for index, arguments in enumerate(cases):
            out = self.root / ("bad-transfer-" + str(index))
            with self.subTest(arguments=arguments), patch.object(station, "trace") as call:
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path("qemu"), Path("rom"), Path("flash"), out, **arguments)
                call.assert_not_called()
                self.assertFalse(out.exists())
            with patch("trace_esp8266_rom_boot.socket.socket") as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"), self.root,
                                  1, {}, **arguments)
                connection.assert_not_called()

    def test_real_trace_builds_transfer_argv_before_launch(self):
        words = [0, 1, 2, 3, 0xffffffff]
        for enabled, values in ((False, None), (True, [0] * 5), (True, words), (False, words)):
            with self.subTest(enabled=enabled, values=values), \
                 patch("trace_esp8266_rom_boot.socket.socket") as connection, \
                 patch("trace_esp8266_rom_boot.StoppedQTest",
                       side_effect=RuntimeError("synthetic-launch-boundary")) as launch:
                listener = connection.return_value.__enter__.return_value
                listener.getsockname.return_value = ("127.0.0.1", 1)
                with self.assertRaisesRegex(RuntimeError, "synthetic-launch-boundary"):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"), self.root, 1, {},
                                  pbus_control_approx=True, pbus_word_approx=True,
                                  pbus_transfer_approx=enabled, sdk_pbus_read_words=values)
                launch.assert_called_once()
                argv = launch.call_args.args[0]
                self.assertEqual("driver=esp8266.phy-config,property=pbus-transfer-approx,value=on"
                                 in argv, enabled)
                selected = [arg for arg in argv if arg.startswith(
                    "driver=esp8266.phy-config,property=sdk-pbus-read-word")]
                self.assertEqual(selected, [] if values is None else [
                    f"driver=esp8266.phy-config,property=sdk-pbus-read-word{i},value={value}"
                    for i, value in enumerate(values)])

    def test_pbus_control_is_independent_and_not_network_acceptance(self):
        ordinary = self.run_fake_trace(name="ordinary-control")
        self.assertFalse(ordinary["forwardedControlApprox"])
        self.assertIsNone(ordinary["forwardedControlWord"])
        supplied = self.run_fake_trace(PANIC, name="control", control=True,
                                       control_word=0xffffffff)
        self.assertTrue(supplied["experimentalPbusControlApprox"])
        self.assertTrue(supplied["forwardedControlApprox"])
        self.assertEqual(supplied["forwardedControlWord"], 0xffffffff)
        self.assertFalse(supplied["physicalPbusControlQualified"])
        self.assertFalse(supplied["associationQualified"])
        self.assertFalse(supplied["forwardedMacApprox"])
        self.assertFalse(supplied["forwardedAntApprox"])
        seed_only = self.run_fake_trace(name="control-seed", control_word=0)
        self.assertFalse(seed_only["forwardedControlApprox"])
        self.assertEqual(seed_only["forwardedControlWord"], 0)

    def test_pbus_control_arguments_rejected_before_io(self):
        cases = [dict(pbus_control_approx=v) for v in (None, 0, 1, "on")]
        cases += [dict(sdk_pbus_control=v) for v in (-1, 0x100000000, True, "0")]
        for index, arguments in enumerate(cases):
            out = self.root / ("bad-control-" + str(index))
            with self.subTest(arguments=arguments), patch.object(station, "trace") as call:
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path("qemu"), Path("rom"), Path("flash"), out, **arguments)
                call.assert_not_called()
                self.assertFalse(out.exists())
            with patch("trace_esp8266_rom_boot.socket.socket") as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"), self.root,
                                  1, {}, **arguments)
                connection.assert_not_called()

    def test_real_trace_builds_pbus_control_argv_before_launch(self):
        for enabled, seed in ((False, None), (True, 0), (True, 0xffffffff), (False, 0)):
            with self.subTest(enabled=enabled, seed=seed), \
                 patch("trace_esp8266_rom_boot.socket.socket") as connection, \
                 patch("trace_esp8266_rom_boot.StoppedQTest",
                       side_effect=RuntimeError("synthetic-launch-boundary")) as launch:
                listener = connection.return_value.__enter__.return_value
                listener.getsockname.return_value = ("127.0.0.1", 1)
                with self.assertRaisesRegex(RuntimeError, "synthetic-launch-boundary"):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"), self.root, 1, {},
                                  pbus_control_approx=enabled, sdk_pbus_control=seed)
                launch.assert_called_once()
                argv = launch.call_args.args[0]
                self.assertEqual("driver=esp8266.phy-config,property=pbus-control-approx,value=on"
                                 in argv, enabled)
                selected = [arg for arg in argv if arg.startswith(
                    "driver=esp8266.phy-config,property=sdk-pbus-control,value=")]
                self.assertEqual(selected, [] if seed is None else [
                    "driver=esp8266.phy-config,property=sdk-pbus-control,value=" + str(seed)])

    def test_rf_field_profile_is_independent_and_not_network_acceptance(self):
        ordinary = self.run_fake_trace(name="ordinary-field")
        self.assertFalse(ordinary["forwardedRfFieldApprox"])
        self.assertIsNone(ordinary["forwardedRfFieldWord"])
        supplied = self.run_fake_trace(PANIC, name="field", rf_field=True,
                                       rf_field_word=0xffffffff)
        self.assertTrue(supplied["experimentalRfInitFieldApprox"])
        self.assertTrue(supplied["forwardedRfFieldApprox"])
        self.assertEqual(supplied["forwardedRfFieldWord"], 0xffffffff)
        self.assertFalse(supplied["physicalRfInitFieldBehaviorQualified"])
        self.assertFalse(supplied["associationQualified"])
        self.assertFalse(supplied["forwardedPbusApprox"])
        seed_only = self.run_fake_trace(name="field-seed-only", rf_field_word=0)
        self.assertFalse(seed_only["forwardedRfFieldApprox"])
        self.assertEqual(seed_only["forwardedRfFieldWord"], 0)

    def test_rf_field_arguments_rejected_before_io(self):
        cases = [dict(rf_init_field_approx=v) for v in (None, 0, 1, "on")]
        cases += [dict(sdk_rf_init_field_word=v) for v in (-1, 0x100000000, True, "0")]
        for index, arguments in enumerate(cases):
            out = self.root / ("bad-field-" + str(index))
            with self.subTest(arguments=arguments), patch.object(station, "trace") as call:
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path("qemu"), Path("rom"), Path("flash"),
                                     out, **arguments)
                call.assert_not_called()
                self.assertFalse(out.exists())
            with patch("trace_esp8266_rom_boot.socket.socket") as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"),
                                  self.root, 1, {}, **arguments)
                connection.assert_not_called()

    def test_real_trace_builds_rf_field_argv_before_launch(self):
        for enabled, seed in ((False, None), (True, 0),
                              (True, 0xffffffff), (False, 0)):
            with self.subTest(enabled=enabled, seed=seed), \
                 patch("trace_esp8266_rom_boot.socket.socket") as connection, \
                 patch("trace_esp8266_rom_boot.StoppedQTest",
                       side_effect=RuntimeError("synthetic-launch-boundary")) as launch:
                listener = connection.return_value.__enter__.return_value
                listener.getsockname.return_value = ("127.0.0.1", 1)
                with self.assertRaisesRegex(RuntimeError, "synthetic-launch-boundary"):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"), self.root,
                                  1, {}, rf_init_field_approx=enabled,
                                  sdk_rf_init_field_word=seed)
                launch.assert_called_once()
                argv = launch.call_args.args[0]
                self.assertEqual(
                    "driver=esp8266.phy-config,property=rf-init-field-approx,value=on" in argv,
                    enabled)
                selected = [arg for arg in argv if arg.startswith(
                    "driver=esp8266.phy-config,property=sdk-rf-init-field-word,value=")]
                self.assertEqual(selected, [] if seed is None else [
                    "driver=esp8266.phy-config,property=sdk-rf-init-field-word,value=" + str(seed)])

    def test_mac_profile_is_independent_and_not_network_acceptance(self):
        ordinary = self.run_fake_trace(name="ordinary-field")
        self.assertFalse(ordinary["forwardedMacApprox"])
        self.assertIsNone(ordinary["forwardedMacWord"])
        supplied = self.run_fake_trace(PANIC, name="field", mac=True,
                                       mac_word=0xffffffff)
        self.assertTrue(supplied["experimentalMacPhyControlApprox"])
        self.assertTrue(supplied["forwardedMacApprox"])
        self.assertEqual(supplied["forwardedMacWord"], 0xffffffff)
        self.assertFalse(supplied["physicalMacPhyControlQualified"])
        self.assertFalse(supplied["associationQualified"])
        self.assertFalse(supplied["forwardedPbusApprox"])
        seed_only = self.run_fake_trace(name="field-seed-only", mac_word=0)
        self.assertFalse(seed_only["forwardedMacApprox"])
        self.assertEqual(seed_only["forwardedMacWord"], 0)

    def test_mac_arguments_rejected_before_io(self):
        cases = [dict(mac_phy_control_approx=v) for v in (None, 0, 1, "on")]
        cases += [dict(sdk_mac_phy_control=v) for v in (-1, 0x100000000, True, "0")]
        for index, arguments in enumerate(cases):
            out = self.root / ("bad-field-" + str(index))
            with self.subTest(arguments=arguments), patch.object(station, "trace") as call:
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path("qemu"), Path("rom"), Path("flash"),
                                     out, **arguments)
                call.assert_not_called()
                self.assertFalse(out.exists())
            with patch("trace_esp8266_rom_boot.socket.socket") as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"),
                                  self.root, 1, {}, **arguments)
                connection.assert_not_called()

    def test_real_trace_builds_mac_argv_before_launch(self):
        for enabled, seed in ((False, None), (True, 0),
                              (True, 0xffffffff), (False, 0)):
            with self.subTest(enabled=enabled, seed=seed), \
                 patch("trace_esp8266_rom_boot.socket.socket") as connection, \
                 patch("trace_esp8266_rom_boot.StoppedQTest",
                       side_effect=RuntimeError("synthetic-launch-boundary")) as launch:
                listener = connection.return_value.__enter__.return_value
                listener.getsockname.return_value = ("127.0.0.1", 1)
                with self.assertRaisesRegex(RuntimeError, "synthetic-launch-boundary"):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"), self.root,
                                  1, {}, mac_phy_control_approx=enabled,
                                  sdk_mac_phy_control=seed)
                launch.assert_called_once()
                argv = launch.call_args.args[0]
                self.assertEqual(
                    "driver=esp8266.phy-config,property=mac-phy-control-approx,value=on" in argv,
                    enabled)
                selected = [arg for arg in argv if arg.startswith(
                    "driver=esp8266.phy-config,property=sdk-mac-phy-control,value=")]
                self.assertEqual(selected, [] if seed is None else [
                    "driver=esp8266.phy-config,property=sdk-mac-phy-control,value=" + str(seed)])

    def test_pbus_profile_is_explicit_and_not_network_acceptance(self):
        ordinary = self.run_fake_trace(name="ordinary-pbus")
        self.assertFalse(ordinary["forwardedPbusApprox"])
        self.assertIsNone(ordinary["forwardedPbusWord"])
        supplied = self.run_fake_trace(PANIC, name="pbus", pbus=True,
                                       pbus_word=0x80000000)
        self.assertTrue(supplied["experimentalPbusWordApprox"])
        self.assertTrue(supplied["forwardedPbusApprox"])
        self.assertEqual(supplied["forwardedPbusWord"], 0x80000000)
        self.assertFalse(supplied["experimentalRfInitWordApprox"])
        self.assertFalse(supplied["physicalPbusBehaviorQualified"])
        self.assertFalse(supplied["associationQualified"])
        seed_only = self.run_fake_trace(name="pbus-seed-only", pbus_word=0)
        self.assertFalse(seed_only["forwardedPbusApprox"])
        self.assertEqual(seed_only["forwardedPbusWord"], 0)

    def test_pbus_arguments_rejected_before_io(self):
        cases = [dict(pbus_word_approx=v) for v in (None, 0, 1, "on")]
        cases += [dict(sdk_pbus_word=v) for v in (-1, 0x100000000, True, "0")]
        for index, arguments in enumerate(cases):
            out = self.root / ("bad-pbus-" + str(index))
            with self.subTest(arguments=arguments), patch.object(station, "trace") as call:
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path("qemu"), Path("rom"), Path("flash"),
                                     out, **arguments)
                call.assert_not_called()
                self.assertFalse(out.exists())
            with patch("trace_esp8266_rom_boot.socket.socket") as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"),
                                  self.root, 1, {}, **arguments)
                connection.assert_not_called()

    def test_real_trace_builds_pbus_argv_before_launch(self):
        for enabled, seed in ((False, None), (True, 0),
                              (True, 0xffffffff), (False, 0)):
            with self.subTest(enabled=enabled, seed=seed), \
                 patch("trace_esp8266_rom_boot.socket.socket") as connection, \
                 patch("trace_esp8266_rom_boot.StoppedQTest",
                       side_effect=RuntimeError("synthetic-launch-boundary")) as launch:
                listener = connection.return_value.__enter__.return_value
                listener.getsockname.return_value = ("127.0.0.1", 1)
                with self.assertRaisesRegex(RuntimeError, "synthetic-launch-boundary"):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"),
                                  self.root, 1, {}, pbus_word_approx=enabled,
                                  sdk_pbus_word=seed)
                launch.assert_called_once()
                argv = launch.call_args.args[0]
                self.assertEqual(
                    "driver=esp8266.phy-config,property=pbus-word-approx,value=on" in argv,
                    enabled)
                selected = [arg for arg in argv if arg.startswith(
                    "driver=esp8266.phy-config,property=sdk-pbus-word,value=")]
                self.assertEqual(selected, [] if seed is None else [
                    "driver=esp8266.phy-config,property=sdk-pbus-word,value=" + str(seed)])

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

    def test_sample_requires_explicit_input_even_for_zero(self):
        ordinary = self.run_fake_trace(name="ordinary")
        self.assertFalse(ordinary["syntheticSdkBbSampleProvided"])
        self.assertIsNone(ordinary["forwardedSample"])
        supplied = self.run_fake_trace(name="supplied", sample=0)
        self.assertTrue(supplied["syntheticSdkBbSampleProvided"])
        self.assertEqual(supplied["sdkBbSample"], 0)
        self.assertEqual(supplied["forwardedSample"], 0)
        self.assertFalse(supplied["physicalBbSampleQualified"])

    def test_bad_sample_rejected_before_trace_or_output(self):
        for sample in (-1, station.SDK_BB_SAMPLE_MAX + 1, "0", 0.5, True):
            out = self.root / str(sample)
            with self.subTest(sample=sample), patch.object(station, "trace") as call:
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path("qemu"), Path("rom"), Path("flash"),
                                     out, sdk_bb_sample=sample)
                call.assert_not_called()
                self.assertFalse(out.exists())

    def test_supplied_sample_does_not_qualify_network(self):
        result = self.run_fake_trace(
            "ESP_WIFI_MODE_STA\nwifi_init_sta finished.\n", sample=0x15a3)
        self.assertTrue(result["stationInitFinished"])
        self.assertTrue(result["diagnosticPassed"])
        self.assertFalse(result["associationQualified"])
        self.assertFalse(result["dhcpQualified"])
        self.assertFalse(result["packetExchangeQualified"])

    def test_trace_rejects_bad_sample_before_socket_io(self):
        for sample in (-1, station.SDK_BB_SAMPLE_MAX + 1, "0", 0.5, True):
            with self.subTest(sample=sample), patch(
                    "trace_esp8266_rom_boot.socket.socket") as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"),
                                  self.root, 1, {}, sdk_bb_sample=sample)
                connection.assert_not_called()

    def test_ant_profile_is_explicit_and_independent(self):
        ordinary = self.run_fake_trace(name="ordinary")
        self.assertFalse(ordinary["experimentalAntInitApprox"])
        self.assertFalse(ordinary["forwardedAntApprox"])
        supplied = self.run_fake_trace(name="ant", ant=True)
        self.assertTrue(supplied["experimentalAntInitApprox"])
        self.assertTrue(supplied["forwardedAntApprox"])
        self.assertFalse(supplied["syntheticSdkBbSampleProvided"])
        self.assertFalse(supplied["physicalAntennaBehaviorQualified"])

    def test_ant_profile_rejects_non_boolean_before_io(self):
        for ant in (None, 0, 1, "on"):
            out = self.root / str(ant)
            with self.subTest(ant=ant), patch.object(station, "trace") as call:
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path("qemu"), Path("rom"), Path("flash"),
                                     out, ant_init_approx=ant)
                call.assert_not_called()
                self.assertFalse(out.exists())
            with patch("trace_esp8266_rom_boot.socket.socket") as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"),
                                  self.root, 1, {}, ant_init_approx=ant)
                connection.assert_not_called()

    def test_ant_profile_does_not_qualify_network(self):
        result = self.run_fake_trace(
            "ESP_WIFI_MODE_STA\nwifi_init_sta finished.\n", sample=0, ant=True)
        self.assertTrue(result["diagnosticPassed"])
        self.assertTrue(result["stationInitFinished"])
        self.assertFalse(result["associationQualified"])
        self.assertFalse(result["dhcpQualified"])
        self.assertFalse(result["packetExchangeQualified"])
        self.assertFalse(result["physicalAntennaBehaviorQualified"])


    def test_rf_word_profile_is_explicit_and_independent(self):
        ordinary = self.run_fake_trace(name="ordinary")
        self.assertFalse(ordinary["experimentalRfInitWordApprox"])
        self.assertFalse(ordinary["forwardedRfWordApprox"])
        supplied = self.run_fake_trace(name="rf", rf=True)
        self.assertTrue(supplied["experimentalRfInitWordApprox"])
        self.assertTrue(supplied["forwardedRfWordApprox"])
        self.assertFalse(supplied["experimentalAntInitApprox"])
        self.assertFalse(supplied["syntheticSdkBbSampleProvided"])
        self.assertFalse(supplied["physicalRfControlQualified"])

    def test_rf_word_profile_rejects_non_boolean_before_io(self):
        for rf in (None, 0, 1, "on"):
            out = self.root / str(rf)
            with self.subTest(rf=rf), patch.object(station, "trace") as call:
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path("qemu"), Path("rom"), Path("flash"),
                                     out, rf_init_word_approx=rf)
                call.assert_not_called()
                self.assertFalse(out.exists())
            with patch("trace_esp8266_rom_boot.socket.socket") as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"),
                                  self.root, 1, {}, rf_init_word_approx=rf)
                connection.assert_not_called()

    def test_rf_word_profile_does_not_qualify_network(self):
        result = self.run_fake_trace(
            "ESP_WIFI_MODE_STA\nwifi_init_sta finished.\n", sample=0, ant=True, rf=True)
        self.assertTrue(result["diagnosticPassed"])
        self.assertTrue(result["stationInitFinished"])
        self.assertFalse(result["physicalRfControlQualified"])
        self.assertFalse(result["associationQualified"])
        self.assertFalse(result["dhcpQualified"])
        self.assertFalse(result["packetExchangeQualified"])


    def test_rf_initial_word_is_explicit_and_does_not_enable_profile(self):
        ordinary = self.run_fake_trace(name="ordinary")
        self.assertFalse(ordinary["syntheticRfInitWordProvided"])
        self.assertIsNone(ordinary["sdkRfInitWord"])
        for value in (0, 0x09800000, 0x28123456, 0xffffffff):
            result = self.run_fake_trace(name=str(value), rf_word=value)
            self.assertTrue(result["syntheticRfInitWordProvided"])
            self.assertEqual(result["sdkRfInitWord"], value)
            self.assertEqual(result["forwardedRfInitialWord"], value)
            self.assertFalse(result["experimentalRfInitWordApprox"])
            self.assertFalse(result["physicalRfControlQualified"])

    def test_rf_initial_word_rejects_bad_values_before_io(self):
        for value in (-1, 0x100000000, True, False, "0", 0.5):
            out = self.root / str(value)
            with self.subTest(value=value), patch.object(station, "trace") as call:
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path("qemu"), Path("rom"), Path("flash"),
                                     out, sdk_rf_init_word=value)
                call.assert_not_called()
                self.assertFalse(out.exists())
            with patch("trace_esp8266_rom_boot.socket.socket") as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path("qemu"), Path("rom"), Path("flash"),
                                  self.root, 1, {}, sdk_rf_init_word=value)
                connection.assert_not_called()

    def test_rf_initial_word_does_not_qualify_network(self):
        result = self.run_fake_trace(
            "ESP_WIFI_MODE_STA\nwifi_init_sta finished.\n", sample=0, ant=True,
            rf=True, rf_word=0x28123456)
        self.assertTrue(result["diagnosticPassed"])
        self.assertTrue(result["stationInitFinished"])
        self.assertFalse(result["physicalRfControlQualified"])
        self.assertFalse(result["associationQualified"])
        self.assertFalse(result["dhcpQualified"])
        self.assertFalse(result["packetExchangeQualified"])


if __name__ == "__main__":
    unittest.main()
