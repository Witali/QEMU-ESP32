"""Pure, finite contracts. No real socket, process, guest, compiler or SDK."""
from contextlib import ExitStack
from pathlib import Path
from types import SimpleNamespace
import json
import tempfile
import time
import unittest
from unittest.mock import patch

import observe_spi_assert_stop as a


class FakeSocket:
    def __init__(self, incoming=b'', timeout=5):
        self.incoming = bytearray(incoming)
        self.sent = []
        self.timeout = timeout
        self.closed = False

    def recv(self, count):
        value = bytes(self.incoming[:count]);del self.incoming[:count]
        return value

    def sendall(self, data):self.sent.append(data)
    def settimeout(self, value):self.timeout = value
    def gettimeout(self):return self.timeout
    def shutdown(self, how):pass
    def close(self):self.closed = True


class FakeQMP:
    def __init__(self, timeout=5):
        self.socket = FakeSocket(timeout=timeout)
        self.calls = []

    def execute(self, name, **args):
        self.calls.append((name, args))
        if name == 'human-monitor-command':return '000000003ff64000: 0x12345678'
        return {'running': False}

    def close(self):self.socket.close()


class FakeRSP:
    def __init__(self, code=a.CODE.hex()):self.calls = [];self.code = code
    def exchange(self, command, deadline):
        self.calls.append(command)
        if command == '?':return 'T05thread:1;'
        if command.startswith('m'):return self.code
        return 'OK'
    def send(self, command, deadline):self.calls.append(command)
    def close(self):pass


def packet(data):
    return b'$' + data + b'#' + f'{sum(data) & 255:02x}'.encode()


class Contracts(unittest.TestCase):
    def setUp(self):
        self.stack = ExitStack()
        self.addCleanup(self.stack.close)
        for target in ('socket.socket', 'socket.create_connection', 'subprocess.Popen'):
            self.stack.enter_context(patch.object(
                a.socket if target.startswith('socket.') else a.subprocess,
                target.split('.')[1], side_effect=AssertionError('Real I/O forbidden in pure contracts')))

    def bridge(self, folder, rsp=None):
        value = a.AssertBridge(rsp or FakeRSP(), SimpleNamespace(poll=lambda: None),
                               folder, {}, time.perf_counter() + 30)
        value.qmp = a.SharedQMP(FakeQMP())
        return value

    def test_exact_call8_decode(self):
        self.assertEqual(a.call8_target(a.CODE, a.POINT), a.CALLEE)
        for code in (b'', b'\x25\x2f', b'\x24\x2f\x04'):
            with self.assertRaises(ValueError):a.call8_target(code, a.POINT)

    def test_only_case_local_endpoints_normalize(self):
        source = ['qemu', '-smp', '2', '-serial', 'file:old', '-qmp', 'tcp:old']
        current = ['qemu', '-smp', '2', '-serial', 'file:new', '-qmp', 'tcp:new']
        self.assertEqual(a.instrument_command(current, source, 1234),
                         current + ['-S', '-gdb', 'tcp:127.0.0.1:1234'])
        for bad in (current + ['-S'], current + ['-s'], current + ['-gdb', 'x'],
                    ['qemu', '-smp', '1', *current[3:]]):
            with self.assertRaises(ValueError):a.instrument_command(bad, source, 1234)
        for port in (0, 65536):
            with self.assertRaises(ValueError):a.instrument_command(current, source, port)

    def test_mmio_is_explicit_and_complete(self):
        qmp = FakeQMP()
        self.assertEqual(len(a.MMIO), 12)
        for address in a.MMIO:self.assertEqual(a.mmio_word(qmp, address), 0x12345678)
        for address in (0x3ff64004, 0x3ff4f000, 0):
            with self.assertRaises(ValueError):a.mmio_word(qmp, address)
        qmp.execute = lambda *args, **kwargs: 'empty'
        with self.assertRaises(ValueError):a.mmio_word(qmp, min(a.MMIO))

    def test_rsp_ack_checksum_and_escape(self):
        sock = FakeSocket(b'+' + packet(b'T05'))
        rsp = a.RSP(sock)
        self.assertEqual(rsp.exchange('?', time.perf_counter() + 1), 'T05')
        self.assertEqual(sock.sent, [packet(b'?'), b'+'])
        self.assertEqual(a.RSP(FakeSocket(packet(b'OK}\x04'))).packet(time.perf_counter() + 1), 'OK$')

    def test_rsp_rejects_writes_steps_and_other_reads(self):
        sock = FakeSocket()
        for command in ('M4008431e,3:000000', 'P0=0', 'G00', 's', 'c4008431e',
                        'Z0,4008431e,3', 'Z1,4008430c,3', 'm3ff64000,4'):
            with self.assertRaises(ValueError):a.RSP(sock).send(command, time.perf_counter() + 1)
        self.assertEqual(sock.sent, [])

    def test_rsp_rejects_malformed_or_unbounded_packets(self):
        for incoming in (b'$OK#00', packet(b'a' * 4097), packet(b'a* '), packet(b'}')):
            with self.assertRaises(ValueError):a.RSP(FakeSocket(incoming)).packet(time.perf_counter() + 1)
        with self.assertRaises(EOFError):a.RSP(FakeSocket()).packet(time.perf_counter() + 1)
        with self.assertRaises(TimeoutError):a.RSP(FakeSocket()).byte(time.perf_counter() - 1)
        with self.assertRaises(ValueError):a.RSP(FakeSocket(b'-')).send('?', time.perf_counter() + 1)

    def test_bootstrap_arms_without_execution(self):
        with tempfile.TemporaryDirectory() as temp:
            bridge = self.bridge(Path(temp));bridge.qmp = None
            bridge.bootstrap()
            self.assertEqual(bridge.rsp.calls, ['?', f'Z1,{a.POINT:x},3'])
            self.assertTrue(bridge.meta['bootstrap_complete'])
            self.assertFalse(bridge.meta['guest_resumed'])

    def test_bootstrap_rejects_unsupported_z1(self):
        with tempfile.TemporaryDirectory() as temp:
            bridge = self.bridge(Path(temp))
            bridge.rsp.exchange = lambda command, deadline: 'T05' if command == '?' else ''
            with self.assertRaises(ValueError):bridge.bootstrap()
            self.assertFalse(bridge.armed)

    def test_capture_uses_same_qmp_ram_first_and_separate_phase(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp);bridge = self.bridge(folder);original = bridge.qmp.original
            def capture(qmp, output, layout):
                self.assertIs(qmp.original, original)
                self.assertEqual(original.calls, [])
                qmp.socket.settimeout(.02)
                return {'cpu_registers': ['PC=4008431e', 'PC=40087143'], 'capture_complete': True,
                        'post_fatal_only': True}
            with patch.object(a.spi, 'capture', capture):bridge.handle_stop('T05thread:1;')
            self.assertEqual(len(original.calls), 12)
            self.assertTrue(bridge.meta['capture_qualified'])
            self.assertTrue(bridge.meta['resumed_to_original_assert'])
            self.assertEqual(bridge.rsp.calls, [f'm{a.POINT:x},3', f'z1,{a.POINT:x},3', 'c'])
            self.assertEqual(original.socket.gettimeout(), 5)
            saved = json.loads((folder / 'assert-stop/spi-assert-stop.json').read_text())
            self.assertFalse(saved['post_fatal_only'])
            self.assertFalse(bridge.meta['exact_preceding_interleaving_observed'])

    def test_partial_ram_capture_remains_partial_and_resumes_verified_call(self):
        with tempfile.TemporaryDirectory() as temp:
            bridge = self.bridge(Path(temp))
            result = {'cpu_registers': ['PC=4008431e'], 'capture_complete': False, 'errors': ['fixture']}
            with patch.object(a.spi, 'capture', return_value=result):bridge.handle_stop('T05')
            self.assertFalse(bridge.meta['capture_qualified'])
            self.assertTrue(bridge.meta['trigger_verified'])
            self.assertTrue(bridge.meta['resumed_to_original_assert'])

    def test_wrong_stop_or_code_has_no_qualified_capture_or_resume(self):
        for pc, code in [('PC=4008430c', a.CODE.hex()), ('PC=4008431e', '000000')]:
            with tempfile.TemporaryDirectory() as temp:
                bridge = self.bridge(Path(temp), FakeRSP(code))
                with patch.object(a.spi, 'capture', return_value={'cpu_registers': [pc], 'capture_complete': True}):
                    with self.assertRaises(ValueError):bridge.handle_stop('T05')
                self.assertFalse(bridge.meta['trigger_verified'])
                self.assertNotIn('c', bridge.rsp.calls)
                self.assertEqual(bridge.qmp.original.calls, [])

    def test_mmio_failure_still_removes_only_owned_z1_and_resumes(self):
        with tempfile.TemporaryDirectory() as temp:
            bridge = self.bridge(Path(temp))
            with patch.object(a.spi, 'capture', return_value={'cpu_registers': ['PC=4008431e'], 'capture_complete': True}), \
                 patch.object(a, 'mmio_word', side_effect=OSError('fixture')):
                with self.assertRaises(OSError):bridge.handle_stop('T05')
            self.assertTrue(bridge.meta['resumed_to_original_assert'])
            self.assertFalse(bridge.meta['capture_qualified'])

    def test_shared_qmp_timeout_restored_on_success_and_failure(self):
        for timeout in (None, 5):
            qmp = a.SharedQMP(FakeQMP(timeout))
            with qmp.capture_window():
                qmp.socket.settimeout(.01)
                qmp.execute('query-status')
            self.assertEqual(qmp.socket.gettimeout(), timeout)
            with self.assertRaises(OSError), qmp.capture_window():
                qmp.socket.settimeout(.01);raise OSError('fixture')
            self.assertEqual(qmp.socket.gettimeout(), timeout)
            qmp.deadline = time.perf_counter() - 1
            with self.assertRaises(TimeoutError):qmp.execute('query-status')
            self.assertEqual(qmp.socket.gettimeout(), timeout)

    def test_shared_qmp_requests_and_close_take_same_lock(self):
        calls = []
        class Lock:
            def __enter__(self):calls.append('enter')
            def __exit__(self, *args):calls.append('exit')
        qmp = a.SharedQMP(FakeQMP());qmp.lock = Lock()
        qmp.execute('query-status');qmp.close()
        self.assertEqual(calls, ['enter', 'exit', 'enter', 'exit'])

    def test_original_fatal_identity_is_preserved_and_patches_restore(self):
        for already_stopped in (False, True):
            with tempfile.TemporaryDirectory() as temp:
                bridge = self.bridge(Path(temp));fatal = RuntimeError('original fatal fixture')
                bridge.meta['stop_seen'] = already_stopped
                def predicate(text):raise fatal
                def smoke(process, port, state, flash, factory, *args):
                    client = factory(port)
                    self.assertIs(client.original, original)
                    return engine.assert_engine_uart('fatal')
                original = FakeQMP()
                bridge.start = lambda qmp: setattr(bridge, 'qmp', qmp)
                engine = SimpleNamespace(smoke_test=smoke, assert_engine_uart=predicate)
                old_popen = a.subprocess.Popen
                with patch.object(a.spi, 'capture', side_effect=OSError('fixture')) as capture:
                    with a.patch_controller(engine, lambda *args: None, {'bridge': bridge, 'layout': {}}):
                        with self.assertRaises(RuntimeError) as caught:
                            engine.smoke_test(None, 1, Path(temp), None, lambda port: original, None, None)
                    self.assertIs(caught.exception, fatal)
                    self.assertEqual(capture.call_count, 0 if already_stopped else 1)
                self.assertIs(engine.smoke_test, smoke)
                self.assertIs(engine.assert_engine_uart, predicate)
                self.assertIs(a.subprocess.Popen, old_popen)
                self.assertTrue(bridge.meta['firmware_fatal_seen'])

    def test_original_healthy_predicate_is_not_replaced_with_fake_success(self):
        with tempfile.TemporaryDirectory() as temp:
            bridge = self.bridge(Path(temp));calls = []
            bridge.error = 'fixture-error';bridge.start = lambda qmp: None
            def predicate(text):calls.append(text);return text
            def smoke(process, port, state, flash, factory, *args):
                factory(port);return engine.assert_engine_uart('healthy')
            engine = SimpleNamespace(smoke_test=smoke, assert_engine_uart=predicate)
            with a.patch_controller(engine, None, {'bridge': bridge, 'layout': {}}):
                with self.assertRaises(RuntimeError):
                    engine.smoke_test(None, 1, Path(temp), None, lambda port: FakeQMP(), None, None)
            self.assertEqual(calls, ['healthy'])

    def test_result_never_waives_original_failure_or_claims_firmware_pass(self):
        meta = {'bootstrap_complete': True}
        passed = {'passed': True, 'shutdown': {'exit_code': 0}}
        self.assertEqual(a.classify(0, passed, meta), 'bounded-instrumented-non-reproduction')
        self.assertEqual(a.classify(1, passed, meta), 'original-controller-failed-without-exact-stop')
        self.assertEqual(a.classify(0, {'passed': False}, meta), 'original-controller-failed-without-exact-stop')
        meta.update(stop_seen=True, trigger_verified=True, firmware_fatal_seen=True)
        self.assertEqual(a.classify(1, {}, meta), 'assert-observed-original-firmware-failed')
        self.assertEqual(a.classify(0, passed, meta), 'stop-without-qualified-original-fatal')
        self.assertEqual(a.classify(1, {}, meta, True), 'instrumentation-error')
        self.assertEqual(a.classify(1, {}, {}), 'bootstrap-error')

    def test_reset_phase_never_becomes_pre_fault_ownership_proof(self):
        self.assertEqual(a.spi.uart_fault_phase('assert failed\nRebooting...')['fault_ownership_validity'], 'invalid')
        self.assertEqual(a.spi.uart_fault_phase('assert failed')['fault_ownership_validity'], 'unproven')
        self.assertEqual(a.spi.uart_fault_phase('')['fault_ownership_validity'], 'unproven')


if __name__ == '__main__':
    unittest.main(verbosity=2)
