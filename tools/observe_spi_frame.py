#!/usr/bin/env python3
"""Observe the frozen component controller's first fatal through its own QMP."""
import argparse
import importlib.util
import json
from pathlib import Path
import sys
import observe_spi_curcs as spi

sys.dont_write_bytecode = True


def value(args, flag):
    if args.count(flag) != 1 or args.index(flag) + 1 >= len(args):
        raise ValueError('One explicit argument required: ' + flag)
    return args[args.index(flag) + 1]


def check_args(args, elf):
    if args.count('--returned-menu') != 1 or value(args, '--audio-mode') != 'music-off' or value(args, '--clock-mode') != 'icount':
        raise ValueError('Only the frozen music-off/icount/returned-menu case is admitted')
    if Path(value(args, '--build')).resolve() != elf.resolve().parent:
        raise ValueError('Exact case ELF/build mismatch')
    return Path(value(args, '--output')).resolve()


def run_observed(frame, layout, state, uart):
    helper, runtime = frame.helper, frame.runtime
    if helper.runtime is not runtime:
        raise ValueError('Original controller/helper runtime identity differs')
    original_assert, original_qmp = helper.assert_engine_uart, runtime.QMP
    original_phase = spi.saved_uart_fault_phase
    holder = {}
    metadata = {'fatal_seen': False, 'capture_completed': False,
                'original_predicates_changed': False, 'same_original_qmp_handle': True,
                'uart_source_basename': uart.name}

    def phase(_state):
        try:
            with uart.open('rb') as stream:
                raw = stream.read(16 * 1024 * 1024 + 1)
            if len(raw) > 16 * 1024 * 1024:
                return {'fault_ownership_validity': 'unproven', 'reason': 'uart-exceeds-read-bound'}
            return spi.uart_fault_phase(raw.decode(errors='replace'))
        except OSError:
            return {'fault_ownership_validity': 'unproven', 'reason': 'uart-unavailable'}

    def monitored_qmp(*args, **kwargs):
        qmp = original_qmp(*args, **kwargs)
        holder['qmp'] = qmp
        return qmp

    def observed_assert(text):
        try:
            return original_assert(text)
        except RuntimeError:
            if not metadata['fatal_seen']:
                metadata['fatal_seen'] = True
                qmp = holder.get('qmp');old_timeout = None;timeout_known = False
                try:
                    if qmp is None:raise RuntimeError('Original QMP is unavailable')
                    old_timeout = qmp.socket.gettimeout()
                    timeout_known = True
                    spi.saved_uart_fault_phase = phase
                    result = spi.capture(qmp, state, layout)
                    metadata['capture_completed'] = result['capture_complete']
                    metadata['uart_fault_phase'] = result.get('uart_fault_phase')
                except Exception as error:
                    metadata['capture_error_type'] = type(error).__name__
                finally:
                    spi.saved_uart_fault_phase = original_phase
                    if qmp is not None and timeout_known:
                        try:qmp.socket.settimeout(old_timeout)
                        except Exception as error:metadata['timeout_restore_error_type'] = type(error).__name__
            raise

    helper.assert_engine_uart = observed_assert
    runtime.QMP = monitored_qmp
    try:
        result = frame.main()
        metadata['original_controller_return'] = result
        return result
    finally:
        helper.assert_engine_uart = original_assert
        runtime.QMP = original_qmp
        spi.saved_uart_fault_phase = original_phase
        (state / 'fatal-observer.json').write_text(json.dumps(metadata, indent=2) + '\n')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--runner', type=Path, required=True)
    p.add_argument('--elf', type=Path, required=True)
    p.add_argument('--capture-directory', type=Path, required=True)
    p.add_argument('runner_args', nargs=argparse.REMAINDER)
    a = p.parse_args();args = a.runner_args[1:] if a.runner_args[:1] == ['--'] else a.runner_args
    runner = a.runner.resolve(strict=True);output = check_args(args, a.elf)
    state = a.capture_directory.resolve();task = Path(__file__).resolve().parents[1]
    if state.exists() or not state.is_relative_to(task / '.build'):
        raise ValueError('Fresh task-local capture directory required')
    if output.exists() or not output.is_relative_to(runner.parents[2] / 'build'):
        raise ValueError('Fresh original application ignored output required')
    layout = spi.elf_layout(a.elf.resolve(strict=True))
    state.mkdir(parents=True)
    (state / 'elf-state-layout.json').write_text(json.dumps(layout, indent=2) + '\n')
    sys.path.insert(0, str(runner.parent))
    spec = importlib.util.spec_from_file_location('spi_frame_original', runner)
    frame = importlib.util.module_from_spec(spec);spec.loader.exec_module(frame)
    sys.argv = [str(runner), *args]
    return run_observed(frame, layout, state, output / 'uart-private.log')


if __name__ == '__main__':raise SystemExit(main())
