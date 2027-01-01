#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure explicit-input and transport-boundary tests; never start QEMU or serial."""

from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import test_esp8266_sdk_station as station
import trace_esp8266_rom_boot as tracer


class ChannelControlObserverTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)

    def tearDown(self):
        self.temporary.cleanup()

    def test_explicit_boolean_input_presence_and_uint32_range(self):
        for enabled, word in ((False, None), (True, 0), (True, 0xffffffff),
                              (True, 0xa0501234)):
            tracer.validate_rf_channel_control_options(enabled, word)
        for enabled, word in ((True, None), (False, 0), (1, 0), ('on', 0),
                              (None, None), (True, True), (True, -1),
                              (True, 0x100000000), (True, '0')):
            with self.subTest(enabled=enabled, word=word), self.assertRaises(RuntimeError):
                tracer.validate_rf_channel_control_options(enabled, word)

    def test_rejected_configuration_never_opens_transport_or_creates_output(self):
        for i, options in enumerate((dict(rf_channel_control_approx=True),
            dict(sdk_rf_channel_control=0), dict(rf_channel_control_approx=True,
                                                   sdk_rf_channel_control=-1))):
            with self.subTest(options=options), patch.object(station, 'trace') as call:
                out = self.root / str(i)
                with self.assertRaises(RuntimeError):
                    station.diagnose(Path('qemu'), Path('rom'), Path('flash'), out, **options)
                call.assert_not_called()
                self.assertFalse(out.exists())
            with patch.object(tracer.socket, 'socket') as socket:
                with self.assertRaises(RuntimeError):
                    tracer.trace(Path('qemu'), Path('rom'), Path('flash'), self.root, 1, {}, **options)
                socket.assert_not_called()

    def test_profile_forwarding_preserves_unqualified_hardware_and_network_flags(self):
        def trace(qemu, rom, flash, out, seconds, result, *args, **options):
            result.update(diagnosticCollected=True, qmpQuit=True, eof=True,
                          exitCode=0, controllerErrors=0, tracePhase='complete',
                          forwardedProfile=options['rf_channel_control_approx'],
                          forwardedInput=options['sdk_rf_channel_control'])
            (out / 'uart.bin').write_bytes(b'')
            (out / 'mmio.log').write_bytes(b'')
        with patch.object(station, 'trace', trace):
            old = station.diagnose(Path('qemu'), Path('rom'), Path('flash'), self.root / 'old')
            new = station.diagnose(Path('qemu'), Path('rom'), Path('flash'), self.root / 'new',
                                   rf_channel_control_approx=True, sdk_rf_channel_control=0)
        self.assertFalse(old['forwardedProfile'])
        self.assertIsNone(old['forwardedInput'])
        self.assertTrue(new['forwardedProfile'])
        self.assertEqual(new['forwardedInput'], 0)
        self.assertTrue(new['syntheticRfChannelControlProvided'])
        for key in ('physicalRfChannelControlQualified', 'rfChannelControlResetQualified',
                    'associationQualified', 'dhcpQualified', 'packetExchangeQualified'):
            self.assertFalse(new[key])

    def test_actual_argv_contains_only_explicit_driver_property_and_input(self):
        for enabled, word in ((False, None), (True, 0), (True, 0xffffffff)):
            with self.subTest(enabled=enabled, word=word), patch.object(tracer.socket, 'socket') as sock, \
                 patch.object(tracer, 'StoppedQTest', side_effect=RuntimeError('synthetic-boundary')) as launch:
                sock.return_value.__enter__.return_value.getsockname.return_value = ('127.0.0.1', 1)
                with self.assertRaisesRegex(RuntimeError, 'synthetic-boundary'):
                    tracer.trace(Path('qemu'), Path('rom'), Path('flash'), self.root, 1, {},
                                 rf_channel_control_approx=enabled, sdk_rf_channel_control=word)
                launch.assert_called_once()
                argv = launch.call_args.args[0]
                self.assertEqual(argv.count('driver=esp8266.phy-config,property=rf-channel-control-approx,value=on'), int(enabled))
                inputs = [value for value in argv if value.startswith('driver=esp8266.phy-config,property=sdk-rf-channel-control,')]
                self.assertEqual(inputs, [f'driver=esp8266.phy-config,property=sdk-rf-channel-control,value={word}'] if enabled else [])


if __name__ == '__main__':
    unittest.main()
