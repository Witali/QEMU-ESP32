#!/usr/bin/env python3
"""Pinned reset-policy observation. Default is read-only input preflight.

Execution and tests require separate released slots. No debugger, guest writes,
healthy-state polling, changed firmware/model/SDK or relaxed fatal predicate.
"""
import argparse
from contextlib import contextmanager
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import subprocess
import sys
import threading
import time

import observe_spi_curcs as spi

sys.dont_write_bytecode = True
ELF_SHA = 'b271ffbd6b04eeab7463e5e6ee2c970ce4d3a78bc9a9d43e5afe0e525a9496d5'
FLASH_SHA = '2e4515e8ecd6a762c59a78369e686a154c31e7b53e74216046008e64a4a7d652'
POLICY = ['-no-reboot', '-action', 'shutdown=pause']
FORBIDDEN = {'-S', '-s', '-gdb', '-singlestep', '-one-insn-per-tb',
             '-no-reboot', '-no-shutdown', '-action'}


def utc():return datetime.now(timezone.utc).isoformat()


def save(path, value):
    path.write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')


def digest(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):h.update(chunk)
    return h.hexdigest()


def normalized(command):
    values = list(command)
    if any(str(value).split('=', 1)[0] in FORBIDDEN for value in values):
        raise ValueError('Original launch already has reset/debug policy; do not duplicate or override it')
    for flag in ('-serial', '-qmp'):
        if values.count(flag) != 1 or values.index(flag) + 1 == len(values):
            raise ValueError('One original UART/QMP endpoint required')
        values[values.index(flag) + 1] = '<case-local>'
    return values


def policy_command(constructed, reference):
    if normalized(constructed) != normalized(reference):
        raise ValueError('Constructed original launch differs from frozen failure')
    return [*constructed, *POLICY]


class SharedQMP:
    """One original client/socket; deadlines apply only inside fatal capture."""
    def __init__(self, original):
        self.original = original;self.socket = original.socket
        self.lock = threading.RLock();self.deadline = None

    def execute(self, command, **args):
        with self.lock:
            old = self.socket.gettimeout()
            try:
                if self.deadline is not None:
                    remaining = self.deadline - time.perf_counter()
                    if remaining <= 0:raise TimeoutError('Fatal observation deadline')
                    self.socket.settimeout(min(2, remaining, old) if old is not None else min(2, remaining))
                return self.original.execute(command, **args)
            finally:
                self.socket.settimeout(old)

    @contextmanager
    def bounded(self, deadline):
        with self.lock:
            previous, old = self.deadline, self.socket.gettimeout()
            self.deadline = min(previous, deadline) if previous is not None else deadline
            try:yield
            finally:
                self.deadline = previous;self.socket.settimeout(old)

    def close(self):
        with self.lock:self.original.close()


def observe_after_fatal(qmp, state, layout, meta):
    """Called only after the unchanged original UART predicate has raised."""
    started = time.perf_counter();deadline = started + 15
    meta.update(observation_started_utc=utc(), status_wait='pending', capture='not-attempted',
                same_original_qmp=True, shutdown_status_verified=False,
                request_reason_observed=False, failed_call_seam_preserved=False,
                exact_preceding_interleaving_observed=False)
    try:
        with qmp.bounded(deadline):
            wait_deadline = min(deadline, started + 5)
            with qmp.bounded(wait_deadline):
                while time.perf_counter() < wait_deadline:
                    status = qmp.execute('query-status')
                    meta['last_pre_capture_status'] = status
                    if time.perf_counter() > wait_deadline:break
                    if status.get('running') is False and status.get('status') == 'shutdown':
                        phase = ('post-panic/pre-intercepted-reset policy stop; request reason unobserved'
                                 if meta.get('panic_marker_seen') else
                                 'post-predicate shutdown; panic/reset reason unproven')
                        meta.update(shutdown_status_verified=True, status_wait='shutdown-observed',
                                    shutdown_observed_utc=utc(), phase=phase)
                        break
                    time.sleep(min(.02, max(0, wait_deadline - time.perf_counter())))
            if not meta['shutdown_status_verified']:
                meta['status_wait'] = 'shutdown-not-observed'
                return
            # Persist the original shutdown label before the legacy reader's stop.
            meta['uart_fault_phase_before_capture'] = spi.saved_uart_fault_phase(state)
            save(state / 'spi-reset-pause-phase.json', meta)
            try:
                result = spi.capture(qmp, state, layout)
                result = dict(result, pre_capture_shutdown=meta['last_pre_capture_status'],
                              observation_phase=meta['phase'], request_reason_observed=False,
                              failed_call_seam_preserved=False)
                save(state / 'spi-reset-pause.json', result)
                meta['capture'] = 'complete' if result['capture_complete'] else 'partial'
            except Exception as error:
                meta.update(capture='observer-error', capture_error_type=type(error).__name__)
    except Exception as error:
        meta.update(status_wait='observer-error', status_error_type=type(error).__name__)
    finally:
        meta['uart_fault_phase_after_capture'] = spi.saved_uart_fault_phase(state)
        meta['observation_host_seconds'] = time.perf_counter() - started
        meta['observation_ended_utc'] = utc()
        save(state / 'spi-reset-pause-phase.json', meta)


@contextmanager
def patch_controller(engine, launch, holder):
    old_smoke, old_assert, old_popen = engine.smoke_test, engine.assert_engine_uart, subprocess.Popen
    def observed_smoke(process, port, state, flash, factory, wait_until, read_ppm, expected_sd=None):
        if Path(state).resolve() != holder['state']:
            raise ValueError('Original state path differs')
        def shared_factory(*args, **kwargs):
            if holder.get('qmp') is not None:raise ValueError('Only the original single QMP client is allowed')
            holder['qmp'] = SharedQMP(factory(*args, **kwargs))
            return holder['qmp']
        def observed_assert(text):
            try:return old_assert(text)
            except RuntimeError as fatal:
                if 'fatal' not in holder:
                    holder['fatal'] = fatal
                    holder['meta']['original_fatal_seen'] = True
                    holder['meta']['panic_marker_seen'] = bool(re.search(r'Guru Meditation|assert failed|abort\(\)', text))
                    try:
                        if holder.get('qmp') is None:raise RuntimeError('Original QMP unavailable')
                        observe_after_fatal(holder['qmp'], state, holder['layout'], holder['meta'])
                    except Exception as error:
                        holder['meta']['observer_error_type'] = type(error).__name__
                raise
        engine.assert_engine_uart = observed_assert
        try:
            return old_smoke(process, port, state, flash, shared_factory, wait_until, read_ppm, expected_sd)
        except BaseException:
            if 'fatal' in holder:raise holder['fatal']
            raise
        finally:
            engine.assert_engine_uart = old_assert
            try:save(state / 'reset-pause-observer.json', holder['meta'])
            except Exception as error:
                holder['meta']['receipt_error_type'] = type(error).__name__
                if 'fatal' not in holder:raise
    engine.smoke_test = observed_smoke;subprocess.Popen = launch
    try:yield
    finally:
        engine.smoke_test = old_smoke;engine.assert_engine_uart = old_assert;subprocess.Popen = old_popen


def classify(code, report, meta, error):
    if meta.get('original_fatal_seen'):
        if meta.get('observer_error_type'):return 'firmware-failed-observer-error'
        if not meta.get('shutdown_status_verified'):
            return 'firmware-failed-' + meta.get('status_wait', 'observation-unavailable')
        return 'firmware-failed-shutdown-capture-' + meta.get('capture', 'not-attempted')
    if error:return 'observer-or-controller-error'
    if code == 0 and report.get('passed') is True and report.get('shutdown', {}).get('exit_code') == 0:
        return 'bounded-reset-policy-non-reproduction'
    return 'original-controller-failed-without-fatal-observation'


def preflight(plan, worker=False):
    task = Path(__file__).resolve().parents[1];out = Path(plan['output']).resolve()
    if not out.is_relative_to(task / '.build') or (out.exists() and not worker) or (out / 'state').exists():
        raise ValueError('Fresh task-local output required; preserve all previous cases')
    if (plan['controller_seconds'], plan['outer_seconds'], plan['capture_seconds'],
        plan['status_wait_seconds'], plan['cleanup_seconds']) != (1400, 1410, 15, 5, 10):
        raise ValueError('Declared bounds differ')
    pins = plan['files']
    if any(digest(row['path']) != row['sha256'] for row in pins.values()):
        raise ValueError('Pinned source/input mismatch')
    if Path(pins['adapter']['path']).resolve() != Path(__file__).resolve():raise ValueError('Wrong adapter')
    for key, expected in [('elf', ELF_SHA), ('flash', FLASH_SHA), ('qemu', spi.QEMU_SHA)]:
        if pins[key]['sha256'] != expected:raise ValueError('Wrong frozen image/model')
    original = json.loads(Path(pins['original_terminal']['path']).read_text())['argv']
    if Path(original[1]).resolve() != Path(pins['runner']['path']).resolve():raise ValueError('Wrong runner')
    forwarded = list(original[2:]);index = forwarded.index('--state-directory') + 1
    forwarded[index] = str(out / 'state')
    if forwarded != plan['original_runner_args'] or forwarded.count('--test') != 1:
        raise ValueError('Only original full-test output may change')
    for flag, value in [('--display', 'none'), ('--audio-driver', 'none'),
                        ('--clock-mode', 'icount'), ('--sd-timing', 'compat')]:
        if forwarded.count(flag) != 1 or forwarded[forwarded.index(flag) + 1] != value:
            raise ValueError('Original full functional settings required')
    reference = json.loads(Path(pins['original_run']['path']).read_text())['command']
    normalized(reference)
    layout = spi.elf_layout(Path(pins['elf']['path']))
    sizes = {'spi_host_t': 136, 'spi_bus_attr_t': 96, 'spi_bus_lock_t': 64,
             'tskTaskControlBlock': 112, 'pm_lcd_transfer_t': 40, 'field_state': 120}
    if {k: layout['types'][k]['bytes'] for k in sizes} != sizes:raise ValueError('Frozen structure sizes differ')
    for spec in layout['types'].values():
        for item in spec['fields'].values():
            if not 0 <= item['offset'] < item['offset'] + item['bytes'] <= spec['bytes']:
                raise ValueError('Field outside exact type bounds')
    for item in layout['symbols'].values():
        if not 0 < item['bytes'] <= 4096 or not 0x3ff80000 <= item['address'] < item['address'] + item['bytes'] <= 0x40000000:
            raise ValueError('Symbol outside normal internal DRAM')
    return out, layout


def worker(plan, out, layout):
    pins = plan['files'];real_popen = subprocess.Popen
    holder = {'layout': layout, 'state': (out / 'state').resolve(),
              'meta': {'original_fatal_seen': False, 'healthy_polling_added': False,
                       'debugger_used': False, 'firmware_pass_claimed': False}}
    reference = json.loads(Path(pins['original_run']['path']).read_text())['command']
    def launch(command, *args, **kwargs):
        if 'process' in holder or Path(command[0]).resolve() != Path(pins['qemu']['path']).resolve():
            raise ValueError('Only the one pinned QEMU child may launch')
        actual = policy_command(command, reference)
        save(out / 'constructed-original-argv.json', command);save(out / 'actual-child-argv.json', actual)
        process = real_popen(actual, *args, **kwargs);holder['process'] = process
        save(out / 'owned-qemu.json', {'pid': process.pid, 'observed_utc': utc()})
        return process
    runner = Path(pins['runner']['path']);sys.path.insert(0, str(runner.parent))
    import original_engine_test as engine
    code = 1;error = None;old_argv = sys.argv;cleanup_error = None
    try:
        with patch_controller(engine, launch, holder):
            sys.argv = [str(runner), *plan['original_runner_args']]
            runpy.run_path(str(runner), run_name='__main__');code = 0
    except SystemExit as stop:code = stop.code if isinstance(stop.code, int) else 1
    except Exception as failure:error = type(failure).__name__
    finally:
        sys.argv = old_argv;process = holder.get('process')
        if process is not None and process.poll() is None:
            try:process.kill();process.wait(timeout=2)
            except (OSError, subprocess.SubprocessError) as failure:cleanup_error = type(failure).__name__
    report_path = out / 'state/report.json'
    report = json.loads(report_path.read_text()) if report_path.exists() else {}
    status = classify(code, report, holder['meta'], error or cleanup_error)
    result = {'diagnostic_status': status, 'original_controller_exit': code, 'original_report': report,
              'observer': holder['meta'], 'error_type': error, 'cleanup_error_type': cleanup_error,
              'firmware_pass_claimed': False,
              'inputs_unchanged': all(digest(row['path']) == row['sha256'] for row in pins.values())}
    save(out / 'worker-result.json', result)
    return 0 if status == 'bounded-reset-policy-non-reproduction' and result['inputs_unchanged'] else 1


def main(entrypoint=None):
    started = time.perf_counter()
    entrypoint = Path(entrypoint or __file__).resolve()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--plan', required=True, type=Path);parser.add_argument('--execute', action='store_true')
    parser.add_argument('--worker', action='store_true', help=argparse.SUPPRESS)
    args = parser.parse_args();plan = json.loads(args.plan.read_text());out, layout = preflight(plan, args.worker)
    if args.worker:return worker(plan, out, layout)
    if not args.execute:
        print(json.dumps({'prepared_only': True, 'inputs_checked': len(plan['files']), 'debugger': False}));return 0
    out.mkdir(parents=True);save(out / 'pinned-plan.json', plan);save(out / 'elf-state-layout.json', layout)
    save(out / 'owned-owner.json', {'pid': os.getpid(), 'observed_utc': utc()})
    if time.perf_counter() >= started + plan['controller_seconds']:
        raise TimeoutError('Owner preflight exhausted body deadline; no child launched')
    env = os.environ.copy();env['PYTHONDONTWRITEBYTECODE'] = '1'
    env['SPI_RESET_BODY_DEADLINE'] = str(started + plan['controller_seconds'])
    timed_out = False;cleanup_error = None
    with (out / 'controller-private.log').open('wb') as log:
        process = subprocess.Popen([sys.executable, '-B', str(entrypoint), '--plan', str(args.plan.resolve()), '--worker'],
                                   stdout=log, stderr=log, env=env, creationflags=subprocess.CREATE_NO_WINDOW)
        save(out / 'owned-controller.json', {'pid': process.pid, 'observed_utc': utc()})
        try:process.wait(timeout=max(.01, started + plan['controller_seconds'] - time.perf_counter()))
        except subprocess.TimeoutExpired:timed_out = True
        finally:
            if process.poll() is None:
                try:
                    subprocess.run(['taskkill', '/PID', str(process.pid), '/T', '/F'], check=True,
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                   timeout=max(.01, started + plan['outer_seconds'] - time.perf_counter()))
                    process.wait(timeout=max(.01, started + plan['outer_seconds'] - time.perf_counter()))
                except (OSError, subprocess.SubprocessError) as failure:cleanup_error = type(failure).__name__
    save(out / 'terminal.json', {'controller_exit': process.returncode, 'timed_out': timed_out,
                                'cleanup_error_type': cleanup_error, 'ended_utc': utc(),
                                'host_seconds_ownership_only': time.perf_counter() - started,
                                'firmware_pass_claimed': False, 'plan_sha256': digest(args.plan)})
    return process.returncode if not timed_out and not cleanup_error else 1


if __name__ == '__main__':raise SystemExit(main())
