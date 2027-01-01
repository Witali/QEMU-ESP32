#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure channel-option/default/protocol-scope controls; never start a guest."""

from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
import test_esp8266_sdk_station as station


class ChannelObserverTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)

    def tearDown(self):
        self.temporary.cleanup()

    def test_default_and_enabled_profile_forwarding_without_radio_claim(self):
        def trace(qemu, rom, flash, out, seconds, result, *args, **kwargs):
            result.update(diagnosticCollected=True, qmpQuit=True, eof=True,
                          exitCode=0, controllerErrors=0, tracePhase='complete',
                          forwardedChannel=kwargs['rf_i2c_channel_approx'])
            (out / 'uart.bin').write_text('')
            (out / 'mmio.log').write_text('')
        with patch.object(station, 'trace', trace):
            old = station.diagnose(Path('qemu'), Path('rom'), Path('flash'), self.root / 'default')
            new = station.diagnose(Path('qemu'), Path('rom'), Path('flash'), self.root / 'enabled',
                                   rf_i2c_host1_approx=True, rf_i2c_channel_approx=True)
        self.assertFalse(old['forwardedChannel'])
        self.assertTrue(new['forwardedChannel'])
        self.assertTrue(new['experimentalRfI2cChannelApprox'])
        for name in ('physicalRfChannelQualified', 'rfChannelTimingQualified',
                     'associationQualified', 'dhcpQualified', 'packetExchangeQualified'):
            self.assertFalse(new[name])

    def test_invalid_types_are_rejected_before_io(self):
        for index, value in enumerate((None, 0, 1, 'on')):
            with self.subTest(value=value), patch.object(station, 'trace') as call:
                out = self.root / ('bad-' + str(index))
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path('qemu'), Path('rom'), Path('flash'), out,
                                     rf_i2c_host1_approx=True, rf_i2c_channel_approx=value)
                call.assert_not_called()
                self.assertFalse(out.exists())
            with patch('trace_esp8266_rom_boot.socket.socket') as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path('qemu'), Path('rom'), Path('flash'), self.root, 1, {},
                                  rf_i2c_host1_approx=True, rtc_power_approx=True,
                                  rf_i2c_channel_approx=value)
                connection.assert_not_called()

    def test_dependencies_are_not_implicitly_enabled(self):
        with patch.object(station, 'trace') as call:
            with self.assertRaises(RuntimeError):
                station.diagnose(Path('qemu'), Path('rom'), Path('flash'), self.root / 'dependency',
                                 rf_i2c_channel_approx=True)
            call.assert_not_called()
        for host1, rtc in ((False, False), (False, True), (True, False), (True, 1), (True, 'on')):
            with self.subTest(host1=host1, rtc=rtc), \
                 patch('trace_esp8266_rom_boot.socket.socket') as connection:
                with self.assertRaises(RuntimeError):
                    station.trace(Path('qemu'), Path('rom'), Path('flash'), self.root, 1, {},
                                  rf_i2c_host1_approx=host1, rtc_power_approx=rtc,
                                  rf_i2c_channel_approx=True)
                connection.assert_not_called()

    def test_actual_argv_uses_explicit_qom_driver_spelling(self):
        for enabled in (False, True):
            with self.subTest(enabled=enabled), \
                 patch('trace_esp8266_rom_boot.socket.socket') as connection, \
                 patch('trace_esp8266_rom_boot.StoppedQTest',
                       side_effect=RuntimeError('synthetic-launch-boundary')) as launch:
                connection.return_value.__enter__.return_value.getsockname.return_value = ('127.0.0.1', 1)
                with self.assertRaisesRegex(RuntimeError, 'synthetic-launch-boundary'):
                    station.trace(Path('qemu'), Path('rom'), Path('flash'), self.root, 1, {},
                                  rf_i2c_host1_approx=True, rtc_power_approx=True,
                                  rf_i2c_channel_approx=enabled)
                launch.assert_called_once()
                argv = launch.call_args.args[0]
                self.assertEqual(argv.count('driver=esp8266.sar,property=rf-i2c-channel-approx,value=on'),
                                 int(enabled))


if __name__ == '__main__':
    unittest.main()
