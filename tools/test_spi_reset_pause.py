"""Pure reset-policy contracts, authored for a separately released test slot.

No real socket/process/compiler/SDK/guest I/O. Do not run without that release.
"""
from contextlib import ExitStack
from pathlib import Path
from types import SimpleNamespace
import json
import tempfile
import unittest
from unittest.mock import patch

import observe_spi_reset_pause as a


class Clock:
    def __init__(self):self.now = 100.0
    def perf_counter(self):return self.now
    def sleep(self, seconds):self.now += seconds


class Socket:
    def __init__(self, timeout=5):self.timeout = timeout
    def gettimeout(self):return self.timeout
    def settimeout(self, value):self.timeout = value


class QMP:
    def __init__(self, statuses=None, timeout=5):
        self.socket = Socket(timeout);self.statuses = list(statuses or [{'running': False, 'status': 'shutdown'}])
        self.calls = [];self.closed = False
    def execute(self, command, **args):
        self.calls.append((command, args))
        if command != 'query-status':raise AssertionError('Unexpected fixture QMP command')
        value = self.statuses[0]
        if len(self.statuses) > 1:self.statuses.pop(0)
        return value
    def close(self):self.closed = True


class Contracts(unittest.TestCase):
    def setUp(self):
        self.stack = ExitStack();self.addCleanup(self.stack.close)
        self.clock = Clock()
        self.stack.enter_context(patch.object(a.time, 'perf_counter', self.clock.perf_counter))
        self.stack.enter_context(patch.object(a.time, 'sleep', self.clock.sleep))
        self.stack.enter_context(patch.object(a.subprocess, 'Popen', side_effect=AssertionError('Real process forbidden')))
        self.stack.enter_context(patch('socket.socket', side_effect=AssertionError('Real socket forbidden')))
        self.stack.enter_context(patch('socket.create_connection', side_effect=AssertionError('Real connection forbidden')))

    def launch(self):return ['qemu', '-smp', '2', '-display', 'none', '-serial', 'file:old', '-qmp', 'tcp:old']
    def meta(self):return {'original_fatal_seen': True, 'panic_marker_seen': True}

    def test_policy_additions_are_exact_and_only_endpoints_normalize(self):
        original = self.launch();constructed = self.launch()
        constructed[-3] = 'file:new';constructed[-1] = 'tcp:new'
        self.assertEqual(a.policy_command(constructed, original), constructed + ['-no-reboot', '-action', 'shutdown=pause'])
        self.assertEqual(original, self.launch())
        constructed[2] = '1'
        with self.assertRaises(ValueError):a.policy_command(constructed, original)

    def test_debug_and_existing_policy_are_rejected_not_duplicated(self):
        for extra in (['-S'], ['-s'], ['-gdb', 'tcp:x'], ['-gdb=tcp:x'], ['-singlestep'],
                      ['-one-insn-per-tb'], ['-no-reboot'], ['-no-shutdown'],
                      ['-action', 'shutdown=pause'], ['-action=reboot=reset']):
            with self.assertRaises(ValueError):a.policy_command(self.launch() + extra, self.launch() + extra)
        with self.assertRaises(ValueError):a.normalized(['qemu', '-serial', 'file:x'])

    def test_shutdown_is_saved_before_typed_reader_stop(self):
        original = QMP();client = a.SharedQMP(original);meta = self.meta()
        with tempfile.TemporaryDirectory() as temp:
            state = Path(temp);(state / 'uart.log').write_text('assert failed: spi_intr\nRebooting...')
            def capture(actual, folder, layout):
                self.assertIs(actual.original, original)
                self.assertEqual([name for name, args in original.calls], ['query-status'])
                phase = json.loads((folder / 'spi-reset-pause-phase.json').read_text())
                self.assertTrue(phase['shutdown_status_verified'])
                self.assertEqual(phase['last_pre_capture_status']['status'], 'shutdown')
                actual.socket.settimeout(.01)
                return {'capture_complete': True, 'status': {'running': False, 'status': 'paused'}}
            with patch.object(a.spi, 'capture', capture):a.observe_after_fatal(client, state, {}, meta)
            saved = json.loads((state / 'spi-reset-pause.json').read_text())
            self.assertEqual(saved['pre_capture_shutdown']['status'], 'shutdown')
            self.assertFalse(saved['request_reason_observed'])
            self.assertFalse(saved['failed_call_seam_preserved'])
            self.assertEqual(meta['capture'], 'complete')
            self.assertEqual(meta['uart_fault_phase_before_capture']['fault_ownership_validity'], 'invalid')
        self.assertEqual(original.socket.gettimeout(), 5)

    def test_only_verified_shutdown_allows_capture(self):
        for status in ({'running': True, 'status': 'running'}, {'running': False, 'status': 'paused'},
                       {'running': True, 'status': 'shutdown'}):
            with tempfile.TemporaryDirectory() as temp, patch.object(a.spi, 'capture') as capture:
                meta = self.meta();client = a.SharedQMP(QMP([status]))
                a.observe_after_fatal(client, Path(temp), {}, meta)
                capture.assert_not_called()
                self.assertEqual(meta['status_wait'], 'shutdown-not-observed')
                self.assertFalse(meta['shutdown_status_verified'])
                self.assertLessEqual(meta['observation_host_seconds'], 5.000001)

    def test_running_then_shutdown_observes_only_status_until_transition(self):
        original = QMP([{'running': True, 'status': 'running'}, {'running': False, 'status': 'shutdown'}])
        with tempfile.TemporaryDirectory() as temp, patch.object(a.spi, 'capture', return_value={'capture_complete': True}) as capture:
            meta = self.meta();a.observe_after_fatal(a.SharedQMP(original), Path(temp), {}, meta)
            self.assertEqual(len(original.calls), 2);capture.assert_called_once()
            self.assertEqual(meta['status_wait'], 'shutdown-observed')

    def test_late_shutdown_reply_does_not_qualify(self):
        original = QMP()
        def execute(*args, **kwargs):
            self.clock.now += 6;return {'running': False, 'status': 'shutdown'}
        original.execute = execute
        with tempfile.TemporaryDirectory() as temp, patch.object(a.spi, 'capture') as capture:
            meta = self.meta();a.observe_after_fatal(a.SharedQMP(original), Path(temp), {}, meta)
            capture.assert_not_called();self.assertFalse(meta['shutdown_status_verified'])

    def test_partial_capture_is_not_complete(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(a.spi, 'capture', return_value={'capture_complete': False, 'errors': ['fixture']}):
            meta = self.meta();a.observe_after_fatal(a.SharedQMP(QMP()), Path(temp), {}, meta)
            self.assertTrue(meta['shutdown_status_verified']);self.assertEqual(meta['capture'], 'partial')

    def test_capture_error_preserves_verified_phase_and_timeout(self):
        client = a.SharedQMP(QMP(timeout=None))
        def capture(*args):
            client.socket.settimeout(.01);raise OSError('fixture')
        with tempfile.TemporaryDirectory() as temp, patch.object(a.spi, 'capture', capture):
            meta = self.meta();a.observe_after_fatal(client, Path(temp), {}, meta)
            self.assertTrue(meta['shutdown_status_verified'])
            self.assertEqual(meta['capture'], 'observer-error')
            self.assertEqual(meta['capture_error_type'], 'OSError')
        self.assertIsNone(client.socket.gettimeout())

    def test_status_error_is_distinct_and_never_captures(self):
        original = QMP();original.execute = lambda *args, **kwargs: (_ for _ in ()).throw(OSError('fixture'))
        with tempfile.TemporaryDirectory() as temp, patch.object(a.spi, 'capture') as capture:
            meta = self.meta();a.observe_after_fatal(a.SharedQMP(original), Path(temp), {}, meta)
            capture.assert_not_called();self.assertEqual(meta['status_wait'], 'observer-error')
            self.assertEqual(meta['status_error_type'], 'OSError')

    def test_capture_and_status_share_one_total_deadline(self):
        original = QMP();client = a.SharedQMP(original)
        def execute(*args, **kwargs):
            self.clock.now += 4;return {'running': False, 'status': 'shutdown'}
        original.execute = execute
        def capture(actual, *args):
            self.assertEqual(actual.deadline, 115)
            self.clock.now = 115.1
            actual.execute('query-status')
        with tempfile.TemporaryDirectory() as temp, patch.object(a.spi, 'capture', capture):
            meta = self.meta();a.observe_after_fatal(client, Path(temp), {}, meta)
            self.assertEqual(meta['capture'], 'observer-error')
            self.assertEqual(meta['capture_error_type'], 'TimeoutError')
        self.assertEqual(original.socket.gettimeout(), 5)

    def test_nested_timeout_limits_restore_original_socket(self):
        for old in (None, 5):
            client = a.SharedQMP(QMP(timeout=old))
            with client.bounded(115):
                with client.bounded(105):
                    client.execute('query-status');self.assertEqual(client.deadline, 105)
                self.assertEqual(client.deadline, 115)
            self.assertIsNone(client.deadline);self.assertEqual(client.socket.gettimeout(), old)
            with self.assertRaises(OSError), client.bounded(115):
                client.socket.settimeout(.01);raise OSError('fixture')
            self.assertEqual(client.socket.gettimeout(), old)

    def test_shared_lock_serializes_requests_and_close(self):
        calls = []
        class Lock:
            def __enter__(self):calls.append('enter')
            def __exit__(self, *args):calls.append('exit')
        client = a.SharedQMP(QMP());client.lock = Lock()
        client.execute('query-status');client.close()
        self.assertEqual(calls, ['enter', 'exit', 'enter', 'exit'])

    def fixture(self, state, predicate, body):
        original = QMP();engine = SimpleNamespace(assert_engine_uart=predicate)
        def smoke(process, port, actual, flash, factory, *args):
            return body(engine, factory, original)
        engine.smoke_test = smoke
        holder = {'state': state.resolve(), 'layout': {}, 'meta': {'original_fatal_seen': False}}
        return engine, original, holder

    def test_healthy_predicate_has_no_added_status_polling(self):
        calls = []
        def predicate(text):calls.append(text);return text
        def body(engine, factory, original):
            client = factory(1);self.assertIs(client.original, original)
            return engine.assert_engine_uart('healthy')
        with tempfile.TemporaryDirectory() as temp, patch.object(a, 'observe_after_fatal') as observe:
            state = Path(temp);engine, original, holder = self.fixture(state, predicate, body)
            old_smoke, old_popen = engine.smoke_test, a.subprocess.Popen
            with a.patch_controller(engine, None, holder):
                self.assertEqual(engine.smoke_test(None, 1, state, None, lambda port: original, None, None), 'healthy')
            observe.assert_not_called();self.assertEqual(original.calls, []);self.assertEqual(calls, ['healthy'])
            self.assertIs(engine.smoke_test, old_smoke);self.assertIs(engine.assert_engine_uart, predicate)
            self.assertIs(a.subprocess.Popen, old_popen)

    def test_original_fatal_identity_survives_observer_and_finally_failures(self):
        for close_fails in (False, True):
            fatal = RuntimeError('original fatal fixture')
            def predicate(text):raise fatal
            def body(engine, factory, original):
                factory(1)
                try:engine.assert_engine_uart('assert failed: spi_intr')
                finally:
                    if close_fails:raise OSError('fixture close error')
            with tempfile.TemporaryDirectory() as temp, patch.object(a, 'observe_after_fatal', side_effect=OSError('fixture observation')):
                state = Path(temp);engine, original, holder = self.fixture(state, predicate, body)
                with a.patch_controller(engine, None, holder), self.assertRaises(RuntimeError) as caught:
                    engine.smoke_test(None, 1, state, None, lambda port: original, None, None)
                self.assertIs(caught.exception, fatal)
                self.assertTrue(holder['meta']['original_fatal_seen'])
                self.assertTrue(holder['meta']['panic_marker_seen'])

    def test_receipt_write_error_cannot_replace_original_fatal(self):
        fatal = RuntimeError('original fixture')
        def predicate(text):raise fatal
        def body(engine, factory, original):factory(1);engine.assert_engine_uart('abort()')
        with tempfile.TemporaryDirectory() as temp, patch.object(a, 'save', side_effect=OSError('fixture disk')), \
             patch.object(a, 'observe_after_fatal'):
            state = Path(temp);engine, original, holder = self.fixture(state, predicate, body)
            with a.patch_controller(engine, None, holder), self.assertRaises(RuntimeError) as caught:
                engine.smoke_test(None, 1, state, None, lambda port: original, None, None)
            self.assertIs(caught.exception, fatal);self.assertEqual(holder['meta']['receipt_error_type'], 'OSError')

    def test_only_first_fatal_is_observed(self):
        def predicate(text):raise RuntimeError('original fixture')
        def body(engine, factory, original):
            factory(1)
            for _ in range(2):
                try:engine.assert_engine_uart('assert failed')
                except RuntimeError:pass
        with tempfile.TemporaryDirectory() as temp, patch.object(a, 'observe_after_fatal') as observe:
            state = Path(temp);engine, original, holder = self.fixture(state, predicate, body)
            with a.patch_controller(engine, None, holder):
                engine.smoke_test(None, 1, state, None, lambda port: original, None, None)
            observe.assert_called_once()

    def test_second_qmp_connection_is_rejected_before_factory(self):
        def body(engine, factory, original):factory(1);factory(1)
        with tempfile.TemporaryDirectory() as temp:
            state = Path(temp);engine, original, holder = self.fixture(state, lambda text: text, body)
            factory_calls = []
            def factory(port):factory_calls.append(port);return original
            with a.patch_controller(engine, None, holder), self.assertRaises(ValueError):
                engine.smoke_test(None, 1, state, None, factory, None, None)
            self.assertEqual(factory_calls, [1])

    def test_quit_is_original_command_not_blocked_by_wrapper(self):
        original = QMP();calls = []
        original.execute = lambda command, **args: calls.append(command)
        client = a.SharedQMP(original);client.execute('quit');client.close()
        self.assertEqual(calls, ['quit']);self.assertTrue(original.closed)

    def test_result_keeps_original_fatal_failed_even_on_exit_zero(self):
        passed = {'passed': True, 'shutdown': {'exit_code': 0}}
        for capture in ('complete', 'partial', 'observer-error'):
            meta = {'original_fatal_seen': True, 'shutdown_status_verified': True, 'capture': capture}
            self.assertEqual(a.classify(0, passed, meta, None), 'firmware-failed-shutdown-capture-' + capture)
        self.assertEqual(a.classify(1, {}, {'original_fatal_seen': True, 'status_wait': 'shutdown-not-observed'}, None),
                         'firmware-failed-shutdown-not-observed')
        self.assertEqual(a.classify(0, passed, {}, None), 'bounded-reset-policy-non-reproduction')
        self.assertEqual(a.classify(0, {'passed': False}, {}, None), 'original-controller-failed-without-fatal-observation')
        self.assertEqual(a.classify(0, passed, {}, 'OSError'), 'observer-or-controller-error')

    def test_unknown_panic_and_reset_phase_are_not_invented(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(a.spi, 'capture', return_value={'capture_complete': True}):
            state = Path(temp);(state / 'uart.log').write_text('assert failed\nRebooting...')
            meta = {'original_fatal_seen': True, 'panic_marker_seen': False}
            a.observe_after_fatal(a.SharedQMP(QMP()), state, {}, meta)
            self.assertIn('panic/reset reason unproven', meta['phase'])
            self.assertFalse(meta['request_reason_observed'])
            self.assertEqual(meta['uart_fault_phase_before_capture']['fault_ownership_validity'], 'invalid')


if __name__ == '__main__':unittest.main(verbosity=2)
