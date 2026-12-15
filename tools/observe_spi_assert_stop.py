#!/usr/bin/env python3
"""One pinned assert-call observation. Default is source/input preflight only.

Execution requires a separate released slot. No guest memory/register writes,
software breakpoint fallback, stepping, model edits, or changed game predicates.
"""
import argparse
from contextlib import contextmanager
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import socket
import subprocess
import sys
import threading
import time

import observe_spi_curcs as spi

sys.dont_write_bytecode = True
POINT = 0x4008431e
CODE = bytes.fromhex('252f04')
CALLEE = 0x40088610
ELF_SHA = 'b271ffbd6b04eeab7463e5e6ee2c970ce4d3a78bc9a9d43e5afe0e525a9496d5'
FLASH_SHA = '2e4515e8ecd6a762c59a78369e686a154c31e7b53e74216046008e64a4a7d652'
MMIO = {base + off for base in (0x3ff64000, 0x3ff65000)
        for off in (0, 0x28, 0x38, 0x100, 0x104, 0x108)}
COMMANDS = {'?', f'Z1,{POINT:x},3', f'z1,{POINT:x},3', 'c', f'm{POINT:x},3'}


def save(path, value):
    path.write_text(json.dumps(value, indent=2) + '\n')


def digest(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(chunk)
    return h.hexdigest()


def call8_target(code, pc):
    if len(code) != 3 or int.from_bytes(code, 'little') & 63 != 0x25:
        raise ValueError('Exact three-byte CALL8 required')
    offset = int.from_bytes(code, 'little') >> 6
    if offset & (1 << 17):
        offset -= 1 << 18
    return (pc & ~3) + 4 + 4 * offset


def normalize_command(command):
    result = list(command)
    if any(flag in result for flag in ('-S', '-gdb', '-s')):
        raise ValueError('Original command already has debug instrumentation')
    for flag in ('-serial', '-qmp'):
        if result.count(flag) != 1:
            raise ValueError('One original UART/QMP endpoint required')
        result[result.index(flag) + 1] = '<case-local>'
    return result


def instrument_command(original, reference, port):
    if normalize_command(original) != normalize_command(reference):
        raise ValueError('Original constructed launch differs from pinned case')
    if not 0 < port < 65536:
        raise ValueError('Invalid local GDB port')
    return [*original, '-S', '-gdb', f'tcp:127.0.0.1:{port}']


def mmio_word(qmp, address):
    if address not in MMIO:
        raise ValueError('Address outside the explicit SPI MMIO whitelist')
    raw = qmp.execute('human-monitor-command', **{'command-line': f'xp /1wx 0x{address:x}'})
    values = []
    for line in str(raw).splitlines():
        if ':' in line:
            values.extend(re.findall(r'\b0x([0-9a-fA-F]{8})\b', line.split(':', 1)[1]))
    if len(values) != 1:
        raise ValueError('Incomplete SPI read; no guessed zero')
    return int(values[0], 16)


class RSP:
    """ACK-mode remote client, allowing only the five declared command forms."""
    def __init__(self, sock):
        self.socket = sock

    def byte(self, deadline):
        while True:
            remaining = deadline - time.perf_counter()
            if remaining <= 0:
                raise TimeoutError('RSP deadline')
            self.socket.settimeout(min(.25, remaining))
            try:
                value = self.socket.recv(1)
            except socket.timeout:
                continue
            if not value:
                raise EOFError('RSP connection closed')
            return value

    def send(self, command, deadline):
        if command not in COMMANDS:
            raise ValueError('Undeclared RSP command')
        data = command.encode('ascii')
        self.socket.sendall(b'$' + data + b'#' + f'{sum(data) & 255:02x}'.encode())
        if self.byte(deadline) != b'+':
            raise ValueError('RSP command was not acknowledged')

    def packet(self, deadline):
        while self.byte(deadline) != b'$':
            pass
        wire = bytearray()
        while True:
            ch = self.byte(deadline)
            if ch == b'#':
                break
            wire += ch
            if len(wire) > 4096:
                raise ValueError('Oversize RSP packet')
        check = self.byte(deadline) + self.byte(deadline)
        if int(check, 16) != sum(wire) & 255:
            raise ValueError('RSP checksum mismatch')
        self.socket.sendall(b'+')
        decoded = bytearray();escape = False
        for ch in wire:
            if escape:
                decoded.append(ch ^ 0x20);escape = False
            elif ch == 0x7d:
                escape = True
            elif ch == 0x2a:
                raise ValueError('Undeclared RSP run-length encoding')
            else:
                decoded.append(ch)
        if escape:
            raise ValueError('Truncated RSP escape')
        return decoded.decode('ascii')

    def exchange(self, command, deadline):
        self.send(command, deadline)
        return self.packet(deadline)

    def close(self):
        try:
            self.socket.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        self.socket.close()


class SharedQMP:
    """The original client/socket, with serialized requests and a capture limit."""
    def __init__(self, original):
        self.original = original
        self.socket = original.socket
        self.lock = threading.RLock()
        self.deadline = None

    def execute(self, name, **arguments):
        with self.lock:
            old = self.socket.gettimeout()
            try:
                if self.deadline is not None:
                    left = self.deadline - time.perf_counter()
                    if left <= 0:
                        raise TimeoutError('Capture deadline')
                    self.socket.settimeout(min(left, old) if old is not None else left)
                return self.original.execute(name, **arguments)
            finally:
                self.socket.settimeout(old)

    def close(self):
        with self.lock:
            self.original.close()

    @contextmanager
    def capture_window(self):
        with self.lock:
            old = self.socket.gettimeout()
            self.deadline = time.perf_counter() + 15
            try:
                yield self.deadline
            finally:
                self.deadline = None
                self.socket.settimeout(old)


class AssertBridge:
    def __init__(self, rsp, process, output, layout, body_deadline):
        self.rsp, self.process, self.output, self.layout = rsp, process, output, layout
        self.body_deadline = body_deadline
        self.qmp = None;self.thread = None;self.closing = False;self.error = None
        self.armed = False
        self.meta = {'bootstrap_complete': False, 'guest_resumed': False, 'stop_seen': False,
                     'trigger_verified': False, 'capture_qualified': False,
                     'firmware_fatal_seen': False, 'same_original_qmp': True,
                     'exact_preceding_interleaving_observed': False}

    def bootstrap(self):
        deadline = min(self.body_deadline, time.perf_counter() + 10)
        initial = self.rsp.exchange('?', deadline)
        if not initial.startswith(('T', 'S')):
            raise ValueError('Expected initial -S stop')
        if self.rsp.exchange(f'Z1,{POINT:x},3', deadline) != 'OK':
            raise ValueError('Z1 not supported; no fallback')
        self.armed = True;self.meta['bootstrap_complete'] = True

    def start(self, qmp):
        if not self.armed or self.qmp is not None:
            raise ValueError('One armed bootstrap and original QMP required')
        self.qmp = qmp
        self.rsp.send('c', min(self.body_deadline, time.perf_counter() + 2))
        self.meta['guest_resumed'] = True
        self.thread = threading.Thread(target=self.watch, daemon=True, name='spi-assert-stop')
        self.thread.start()

    def handle_stop(self, packet):
        self.meta['stop_seen'] = True;self.meta['rsp_stop'] = packet
        folder = self.output / 'assert-stop';folder.mkdir(exist_ok=False)
        try:
            with self.qmp.capture_window() as deadline:
                result = spi.capture(self.qmp, folder, self.layout)
                # The shared reader's historical filename/flag says post-fatal.
                # This separate receipt binds the actual pre-CALL8 stop phase.
                result = dict(result, post_fatal_only=False,
                              observation_phase='debug stop before failed-branch assert CALL8')
                save(folder / 'spi-assert-stop.json', result)
                pcs = [int(m.group(1), 16) for text in result['cpu_registers']
                       if (m := re.search(r'\bPC\s*=\s*(?:0x)?([0-9a-fA-F]+)', text))]
                code = self.rsp.exchange(f'm{POINT:x},3', deadline)
                if POINT not in pcs or code.lower() != CODE.hex():
                    raise ValueError('Stop PC/code differs from exact failure CALL8')
                self.meta['trigger_verified'] = True
                self.meta['phase'] = 'after failed-condition branch, before assert call'
                self.meta['uart_phase_at_stop'] = spi.saved_uart_fault_phase(self.output / 'state')
                mmio = {f'0x{addr:x}': mmio_word(self.qmp, addr) for addr in sorted(MMIO)}
                save(folder / 'spi-mmio.json', mmio)
                self.meta['capture_qualified'] = bool(result['capture_complete'])
        finally:
            if self.meta['trigger_verified']:
                deadline = min(self.body_deadline, time.perf_counter() + 2)
                if self.rsp.exchange(f'z1,{POINT:x},3', deadline) != 'OK':
                    raise ValueError('Could not remove the one owned Z1')
                self.armed = False
                self.rsp.send('c', deadline)
                self.meta['resumed_to_original_assert'] = True
            save(folder / 'trigger.json', self.meta)

    def watch(self):
        try:
            for _ in range(128):
                packet = self.rsp.packet(self.body_deadline)
                if packet.startswith('O'):
                    continue
                if packet.startswith(('W', 'X')):
                    self.meta['rsp_target_exit'] = packet;return
                if not packet.startswith(('T05', 'S05')):
                    raise ValueError('Unexpected debug stop')
                self.handle_stop(packet)
                return
            raise ValueError('RSP output bound exceeded')
        except Exception as error:
            if not self.closing and not (isinstance(error, EOFError) and self.process.poll() is not None):
                self.error = type(error).__name__
                self.meta['observer_error_type'] = self.error

    def require_healthy(self):
        if self.error:
            raise RuntimeError('SPI assert observer failed: ' + self.error)

    def close(self):
        self.closing = True;self.rsp.close()
        if self.thread:
            self.thread.join(timeout=2)
            if self.thread.is_alive():
                self.error = 'ObserverThreadNotStopped'
                self.meta['observer_error_type'] = self.error


def classify(code, original, meta, observer_error=False):
    if observer_error:
        return 'instrumentation-error'
    if not meta.get('bootstrap_complete'):
        return 'bootstrap-error'
    if meta.get('stop_seen'):
        if meta.get('trigger_verified') and meta.get('firmware_fatal_seen') and code != 0:
            return 'assert-observed-original-firmware-failed'
        return 'stop-without-qualified-original-fatal'
    if code == 0 and original.get('passed') is True and original.get('shutdown', {}).get('exit_code') == 0:
        return 'bounded-instrumented-non-reproduction'
    return 'original-controller-failed-without-exact-stop'


@contextmanager
def patch_controller(engine, popen, holder):
    old_smoke, old_assert, old_popen = engine.smoke_test, engine.assert_engine_uart, subprocess.Popen
    def observed_smoke(process, port, state, flash, QMP, wait_until, read_ppm, expected_sd=None):
        bridge = holder['bridge']
        def shared_factory(*args, **kwargs):
            client = SharedQMP(QMP(*args, **kwargs))
            bridge.start(client)
            return client
        def observed_assert(text):
            try:
                value = old_assert(text)
            except RuntimeError:
                bridge.meta['firmware_fatal_seen'] = True
                if not bridge.meta['stop_seen'] and bridge.qmp is not None:
                    try:
                        with bridge.qmp.capture_window():
                            spi.capture(bridge.qmp, state, holder['layout'])
                    except Exception as error:
                        bridge.meta['uart_fallback_error_type'] = type(error).__name__
                raise
            bridge.require_healthy()
            return value
        engine.assert_engine_uart = observed_assert
        try:
            return old_smoke(process, port, state, flash, shared_factory, wait_until, read_ppm, expected_sd)
        finally:
            engine.assert_engine_uart = old_assert
    engine.smoke_test = observed_smoke;subprocess.Popen = popen
    try:
        yield
    finally:
        engine.smoke_test = old_smoke;engine.assert_engine_uart = old_assert;subprocess.Popen = old_popen


def preflight(plan, worker=False):
    task = Path(__file__).resolve().parents[1];out = Path(plan['output']).resolve()
    if not out.is_relative_to(task / '.build') or (out.exists() and not worker):
        raise ValueError('Fresh task-local output required')
    if (out / 'state').exists():
        raise ValueError('Preserve previous state')
    if (plan['controller_seconds'], plan['outer_seconds'], plan['capture_seconds'], plan['cleanup_seconds']) != (1400, 1410, 15, 10):
        raise ValueError('Declared bounds changed')
    pins = plan['files']
    if any(digest(row['path']) != row['sha256'] for row in pins.values()):
        raise ValueError('Pinned source/input mismatch')
    if Path(pins['adapter']['path']).resolve() != Path(__file__).resolve():
        raise ValueError('Adapter source differs')
    for key, expected in [('elf', ELF_SHA), ('flash', FLASH_SHA), ('qemu', spi.QEMU_SHA)]:
        if pins[key]['sha256'] != expected:
            raise ValueError('Wrong frozen image/model')
    original_argv = json.loads(Path(pins['original_terminal']['path']).read_text())['argv']
    if Path(original_argv[1]).resolve() != Path(pins['runner']['path']).resolve():
        raise ValueError('Original runner path differs')
    original = original_argv[2:]
    forwarded = list(plan['original_runner_args'])
    at = original.index('--state-directory') + 1;original[at] = str(out / 'state')
    if forwarded != original:
        raise ValueError('Only original state-directory may change')
    if forwarded.count('--test') != 1:
        raise ValueError('One unchanged original full-functional test required')
    for flag, value in [('--display', 'none'), ('--audio-driver', 'none'), ('--clock-mode', 'icount'), ('--sd-timing', 'compat')]:
        if forwarded.count(flag) != 1 or forwarded[forwarded.index(flag) + 1] != value:
            raise ValueError('Preserve original full functional launch')
    from elftools.elf.elffile import ELFFile
    with Path(pins['elf']['path']).open('rb') as stream:
        elf = ELFFile(stream)
        symbols = {s.name: s for s in elf.get_section_by_name('.symtab').iter_symbols() if s['st_size']}
        host = symbols['spi_intr']
        if not host['st_value'] <= POINT < POINT + 3 <= host['st_value'] + host['st_size'] or symbols['__assert_func']['st_value'] != CALLEE:
            raise ValueError('Exact assert function ranges differ')
        code = None
        for segment in elf.iter_segments():
            if segment['p_type'] == 'PT_LOAD' and segment['p_vaddr'] <= POINT < POINT + 3 <= segment['p_vaddr'] + segment['p_filesz']:
                offset = POINT - segment['p_vaddr'];code = segment.data()[offset:offset + 3]
        if code != CODE or call8_target(code, POINT) != CALLEE:
            raise ValueError('Exact failure CALL8 differs')
    layout = spi.elf_layout(Path(pins['elf']['path']))
    expected_sizes = {'spi_host_t': 136, 'spi_bus_attr_t': 96, 'spi_bus_lock_t': 64,
                      'tskTaskControlBlock': 112, 'pm_lcd_transfer_t': 40, 'field_state': 120}
    if {k: layout['types'][k]['bytes'] for k in expected_sizes} != expected_sizes:
        raise ValueError('Frozen diagnostic structure sizes differ')
    for spec in layout['types'].values():
        for item in spec['fields'].values():
            if not 0 <= item['offset'] < item['offset'] + item['bytes'] <= spec['bytes']:
                raise ValueError('Diagnostic field outside its exact DWARF structure')
    for item in layout['symbols'].values():
        if not 0 < item['bytes'] <= 4096 or not 0x3ff80000 <= item['address'] < item['address'] + item['bytes'] <= 0x40000000:
            raise ValueError('Diagnostic symbol outside normal internal DRAM')
    return out, layout


def worker(plan, out, layout):
    pins = plan['files'];holder = {'layout': layout};real_popen = subprocess.Popen
    body_deadline = float(os.environ['SPI_ASSERT_BODY_DEADLINE'])
    reference = json.loads(Path(pins['original_run']['path']).read_text())['command']
    def launch(command, *args, **kwargs):
        if 'process' in holder or Path(command[0]).resolve() != Path(pins['qemu']['path']).resolve():
            raise ValueError('Only the one pinned QEMU child may launch')
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0));port = listener.getsockname()[1]
        actual = instrument_command(command, reference, port)
        save(out / 'constructed-original-argv.json', command);save(out / 'actual-child-argv.json', actual)
        process = real_popen(actual, *args, **kwargs);holder['process'] = process
        save(out / 'owned-qemu.json', {'pid': process.pid})
        deadline = min(body_deadline, time.perf_counter() + 10)
        while True:
            try:
                sock = socket.create_connection(('127.0.0.1', port), timeout=min(1, max(.01, deadline - time.perf_counter())))
                break
            except OSError:
                if process.poll() is not None or time.perf_counter() >= deadline:
                    raise TimeoutError('GDB bootstrap unavailable')
                time.sleep(.02)
        bridge = AssertBridge(RSP(sock), process, out, layout, body_deadline);holder['bridge'] = bridge
        bridge.bootstrap()
        return process
    runner = Path(pins['runner']['path']);sys.path.insert(0, str(runner.parent))
    import original_engine_test as engine
    code = 1;error = None;old_argv = sys.argv
    try:
        with patch_controller(engine, launch, holder):
            sys.argv = [str(runner), *plan['original_runner_args']]
            runpy.run_path(str(runner), run_name='__main__')
            code = 0
    except SystemExit as stop:
        code = stop.code if isinstance(stop.code, int) else 1
    except Exception as failure:
        error = type(failure).__name__
    finally:
        sys.argv = old_argv
        bridge = holder.get('bridge');process = holder.get('process')
        if bridge:
            bridge.close()
        if process is not None and process.poll() is None:
            process.kill();process.wait(timeout=2)
    original_path = out / 'state/report.json'
    original = json.loads(original_path.read_text()) if original_path.exists() else {}
    meta = bridge.meta if bridge else {'bootstrap_complete': False}
    result = {'diagnostic_status': classify(code, original, meta, bool(error or (bridge and bridge.error))),
              'original_controller_exit': code, 'original_report': original, 'observer': meta,
              'firmware_pass_claimed': False, 'error_type': error,
              'inputs_unchanged': all(digest(r['path']) == r['sha256'] for r in pins.values())}
    save(out / 'worker-result.json', result)
    return 0 if result['diagnostic_status'] == 'bounded-instrumented-non-reproduction' and result['inputs_unchanged'] else 1


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--plan', type=Path, required=True);p.add_argument('--execute', action='store_true')
    p.add_argument('--worker', action='store_true', help=argparse.SUPPRESS)
    a = p.parse_args();plan = json.loads(a.plan.read_text());out, layout = preflight(plan, a.worker)
    if a.worker:
        return worker(plan, out, layout)
    if not a.execute:
        print(json.dumps({'prepared_only': True, 'inputs_checked': len(plan['files']), 'point': hex(POINT)}));return 0
    out.mkdir(parents=True);save(out / 'pinned-plan.json', plan);save(out / 'elf-state-layout.json', layout)
    save(out / 'owned-owner.json', {'pid': os.getpid()})
    started = time.perf_counter();env = os.environ.copy()
    env['PYTHONDONTWRITEBYTECODE'] = '1';env['SPI_ASSERT_BODY_DEADLINE'] = str(started + 1400)
    timed_out = False;cleanup_error = None
    with (out / 'controller-private.log').open('wb') as log:
        process = subprocess.Popen([sys.executable, '-B', str(Path(__file__).resolve()), '--plan', str(a.plan.resolve()), '--worker'],
                                   stdout=log, stderr=log, env=env, creationflags=subprocess.CREATE_NO_WINDOW)
        save(out / 'owned-controller.json', {'pid': process.pid})
        try:
            process.wait(timeout=max(.01, started + 1400 - time.perf_counter()))
        except subprocess.TimeoutExpired:
            timed_out = True
        finally:
            if process.poll() is None:
                try:
                    subprocess.run(['taskkill', '/PID', str(process.pid), '/T', '/F'], check=True,
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                   timeout=max(.01, started + 1410 - time.perf_counter()))
                    process.wait(timeout=max(.01, started + 1410 - time.perf_counter()))
                except (OSError, subprocess.SubprocessError) as error:
                    cleanup_error = type(error).__name__
    save(out / 'terminal.json', {'controller_exit': process.returncode, 'timed_out': timed_out,
                                'host_seconds_ownership_only': time.perf_counter() - started,
                                'cleanup_error_type': cleanup_error,
                                'firmware_pass_claimed': False, 'plan_sha256': digest(a.plan)})
    return process.returncode if not timed_out and not cleanup_error else 1


if __name__ == '__main__':
    raise SystemExit(main())
