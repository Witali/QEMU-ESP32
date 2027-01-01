#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure reset-sequence option/protocol controls; never open a guest or board."""

from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
import test_esp8266_sdk_station as station
import trace_esp8266_rom_boot as tracer


class PllResetObserverTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)

    def tearDown(self):
        self.temporary.cleanup()

    def test_typed_explicit_option_and_independent_prerequisites(self):
        tracer.validate_rf_i2c_pll_reset_options(False, False, False)
        tracer.validate_rf_i2c_pll_reset_options(True, True, True)
        for enabled, host1, channel in ((None, True, True), (0, True, True),
            (1, True, True), ('on', True, True), (True, False, True),
            (True, True, False), (True, 1, True), (True, True, 'on')):
            with self.subTest(enabled=enabled, host1=host1, channel=channel), self.assertRaises(RuntimeError):
                tracer.validate_rf_i2c_pll_reset_options(enabled, host1, channel)

    def test_invalid_option_fails_before_output_or_transport(self):
        for index, option in enumerate((None, 0, 1, 'on', True)):
            with self.subTest(option=option), patch.object(station, 'trace') as run:
                out = self.root / str(index)
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path('qemu'), Path('rom'), Path('flash'), out,
                                     rf_i2c_pll_reset_approx=option)
                run.assert_not_called()
                self.assertFalse(out.exists())
            with patch.object(tracer.socket, 'socket') as transport:
                with self.assertRaises(RuntimeError):
                    tracer.trace(Path('qemu'), Path('rom'), Path('flash'), self.root,
                                 1, {}, rf_i2c_pll_reset_approx=option)
                transport.assert_not_called()

    def test_actual_argv_keeps_default_and_explicit_property_separate(self):
        for enabled in (False, True):
            with self.subTest(enabled=enabled), patch.object(tracer.socket, 'socket') as sock, \
                 patch.object(tracer, 'StoppedQTest', side_effect=RuntimeError('frozen-launch-boundary')) as run:
                sock.return_value.__enter__.return_value.getsockname.return_value = ('127.0.0.1', 1)
                with self.assertRaisesRegex(RuntimeError, 'frozen-launch-boundary'):
                    tracer.trace(Path('qemu'), Path('rom'), Path('flash'), self.root, 1, {},
                                 rtc_power_approx=True, rf_i2c_host1_approx=True,
                                 rf_i2c_channel_approx=True, rf_i2c_pll_reset_approx=enabled)
                run.assert_called_once()
                argv = run.call_args.args[0]
                self.assertEqual(argv.count('driver=esp8266.sar,property=rf-i2c-pll-reset-approx,value=on'), int(enabled))

    def test_forwarding_does_not_claim_physical_reset_or_network_success(self):
        def trace(qemu, rom, flash, out, seconds, result, *args, **options):
            result.update(diagnosticCollected=True, qmpQuit=True, eof=True,
                          exitCode=0, controllerErrors=0, tracePhase='complete',
                          forwardedPllReset=options['rf_i2c_pll_reset_approx'])
            (out / 'uart.bin').write_text('')
            (out / 'mmio.log').write_text('')
        with patch.object(station, 'trace', trace):
            default = station.diagnose(Path('qemu'), Path('rom'), Path('flash'), self.root / 'default')
            enabled = station.diagnose(Path('qemu'), Path('rom'), Path('flash'), self.root / 'enabled',
                rf_i2c_host1_approx=True, rf_i2c_channel_approx=True, rf_i2c_pll_reset_approx=True)
        self.assertFalse(default['forwardedPllReset'])
        self.assertTrue(enabled['forwardedPllReset'])
        self.assertTrue(enabled['experimentalRfI2cPllResetApprox'])
        for key in ('physicalRfPllResetQualified', 'rfPllResetTimingQualified',
                    'associationQualified', 'dhcpQualified', 'packetExchangeQualified'):
            self.assertFalse(enabled[key])


if __name__ == '__main__':
    unittest.main()
