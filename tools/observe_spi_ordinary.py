#!/usr/bin/env python3
"""One pinned ordinary-control fatal observation; default is input preflight.

Reuse the reset-pause owner, shared QMP and typed reader. Do not edit or relax
the application observer. Execution requires a separately released serial slot.
"""
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

sys.dont_write_bytecode = True
import observe_spi_reset_pause as reset

spi = reset.spi
RUNTIME_SOURCE = 'f177174be08ec91fffa630a49af20b0af126ae2e'
OBSERVER_SOURCE = '6fef12186155b504a22b604a46e7a40948018d46'
EXPECTED = {
    'runner': '151f48a5043c0f2045ff4d836545764f276fe8dc0942f4c4d955b57a139f626f',
    'elf': '5b7dbb611cbbbff13f4dff60222324b90cf8b2afef5aac40c452f33286cc85dc',
    'flash': '2d83c8da88b81130dd5f75bf5b3f83a995c40f45ab5d031fe159c8139cecb13e',
    'sd': '53a067f10f2945d322c27f571037c2a66a16a309f238556f069af5f489147c2a',
    'qemu': spi.QEMU_SHA,
}
ROLES = set(EXPECTED) | {
    'adapter', 'reset_owner', 'typed_reader', 'python', 'frame_parser',
    'probe_helper', 'runtime', 'engine_predicate', 'board', 'clock',
    'shutdown_helper', 'audio_parser', 'manifest', 'sdk_terminal',
    'ordinary_terminal', 'original_launch', 'original_report',
}
SCALARS = {
    'spi_host_t': {'id', 'cur_cs', 'bus_attr', 'device_acquiring_lock', 'polling'},
    'spi_bus_attr_t': {'lock'},
    'spi_bus_lock_t': {'status', 'acquiring_dev', 'in_isr', 'acq_dev_bg_active', 'host_id'},
    'pm_lcd_transfer_t': {'x', 'y', 'width', 'height', 'next_y', 'stripe', 'pending', 'ok'},
    'field_state': {'words', 'phase', 'submitted', 'completed', 'errors', 'transfer_started'},
}


def preflight(plan, worker=False):
    task = Path(__file__).resolve().parents[1]
    pins = plan['files'];out = Path(plan['output']).resolve()
    state = Path(plan['state_output']).resolve()
    if set(pins) != ROLES or (plan['runtime_source'], plan['observer_source']) != (RUNTIME_SOURCE, OBSERVER_SOURCE):
        raise ValueError('Wrong source identities or incomplete exact input set')
    if (plan['controller_seconds'], plan['outer_seconds'], plan['capture_seconds'],
        plan['status_wait_seconds'], plan['cleanup_seconds']) != (180, 190, 15, 5, 10):
        raise ValueError('Only the reviewed 180/190/15/5/10 bounds are admitted')
    if plan['actual_additions'] != reset.POLICY or plan['uart_filename'] != 'uart-private.log':
        raise ValueError('Wrong launch delta or UART source')
    if not out.is_relative_to((task / '.build').resolve()) or (out.exists() and not worker) or state.exists():
        raise ValueError('Fresh owner and ordinary output required')
    if worker and (not out.is_dir() or not time.perf_counter() < float(os.environ.get('SPI_RESET_BODY_DEADLINE', '0')) <= time.perf_counter() + 180):
        raise ValueError('Worker requires its bounded existing owner')
    if any(reset.digest(row['path']) != row['sha256'] for row in pins.values()):
        raise ValueError('Frozen source/input mismatch; no QEMU launched')
    for role, expected in EXPECTED.items():
        if pins[role]['sha256'] != expected:raise ValueError('Wrong frozen ' + role)
    for role, path in [('adapter', __file__), ('reset_owner', reset.__file__), ('typed_reader', spi.__file__)]:
        if Path(pins[role]['path']).resolve() != Path(path).resolve():raise ValueError('Wrong helper path')
    if Path(sys.executable).resolve() != Path(pins['python']['path']).resolve():raise ValueError('Wrong Python owner')
    runner = Path(pins['runner']['path']).resolve();app = runner.parents[2]
    expected_paths = {
        'frame_parser': app / 'research/hybrid-sprites/observe_frame_cpu.py',
        'probe_helper': app / 'research/graphics-attribution/qemu_probe.py',
        'runtime': app / 'qemu/run.py', 'engine_predicate': app / 'qemu/original_engine_test.py',
        'board': app / 'qemu/cyd_board.py', 'clock': app / 'qemu/sd_timing.py',
        'shutdown_helper': app / 'qemu/work_shutdown.py', 'audio_parser': app / 'tools/audio_continuity.py',
    }
    if any(Path(pins[k]['path']).resolve() != p.resolve() for k, p in expected_paths.items()):
        raise ValueError('Imported application source paths differ')
    case = Path(pins['elf']['path']).resolve().parent
    if state != case / 'ordinary-spi-reset-pause-01' or not state.is_relative_to(app / 'build'):
        raise ValueError('Wrong explicitly bounded ordinary output')
    terminal = json.loads(Path(pins['ordinary_terminal']['path']).read_text())
    sdk = json.loads(Path(pins['sdk_terminal']['path']).read_text())
    if terminal['source'] != RUNTIME_SOURCE or sdk['source'] != RUNTIME_SOURCE or sdk['passed'] is not True:
        raise ValueError('Runtime image source receipt differs')
    if terminal['observer_source'] != OBSERVER_SOURCE or terminal['observer_sha256'] != EXPECTED['runner']:
        raise ValueError('Original observer source receipt differs')
    failed = json.loads(Path(pins['original_report']['path']).read_text())
    if failed['passed'] is not False or failed['inputs'] != {k: EXPECTED[k] for k in ('flash', 'sd', 'qemu')}:
        raise ValueError('Original failed control receipt differs')
    original = terminal['argv']
    if original[:3] != [pins['python']['path'], '-B', pins['runner']['path']]:
        raise ValueError('Wrong original ordinary controller')
    forwarded = list(original[3:])
    if forwarded.count('--output') != 1:raise ValueError('One original output required')
    forwarded[forwarded.index('--output') + 1] = str(state)
    if forwarded != plan['original_runner_args']:raise ValueError('Only ordinary output may change')
    for flag, value in [('--build', str(case)), ('--audio-mode', 'full'), ('--clock-mode', 'icount'),
                        ('--icount-policy', 'serial-no-sleep'), ('--sd-image', pins['sd']['path'])]:
        if forwarded.count(flag) != 1 or forwarded[forwarded.index(flag) + 1] != value:
            raise ValueError('Original ordinary settings differ')
    if forwarded.count('--returned-menu') != 1:raise ValueError('Original three-window sequence required')
    reference = json.loads(Path(pins['original_launch']['path']).read_text())['argv']
    reset.normalized(reference)
    for flag, value in [('-accel', 'tcg,thread=single'), ('-icount', 'shift=3,align=off,sleep=off'),
                        ('-audiodev', 'none,id=pm_audio')]:
        if reference.count(flag) != 1 or reference[reference.index(flag) + 1] != value:
            raise ValueError('Wrong frozen launch policy')
    layout = spi.elf_layout(Path(pins['elf']['path']))
    # Offsets/sizes come from this exact ELF, never the older hot99 image.
    for spec in layout['types'].values():
        if not 0 < spec['bytes'] <= 4096:raise ValueError('Unbounded type')
        for item in spec['fields'].values():
            if not 0 <= item['offset'] < item['offset'] + item['bytes'] <= spec['bytes']:
                raise ValueError('Field outside declared type')
    for kind, names in SCALARS.items():
        for name in names:
            if layout['types'][kind]['fields'][name]['bytes'] not in (1, 2, 4):
                raise ValueError('Typed capture whitelist requires scalar fields')
    for item in layout['symbols'].values():
        if not 0 < item['bytes'] <= 4096 or not 0x3ff80000 <= item['address'] < item['address'] + item['bytes'] <= 0x40000000:
            raise ValueError('Symbol outside internal DRAM')
    if layout['types']['tskTaskControlBlock']['fields']['pcTaskName']['bytes'] != 16:
        raise ValueError('Exactly 16 task-name bytes required')
    symbols = layout['symbols']
    if (symbols['active_transfer']['bytes'] != 4 or symbols['bus_driver_ctx']['bytes'] < 12
        or symbols['pxCurrentTCBs']['bytes'] < 8 or symbols['field']['bytes'] != layout['types']['field_state']['bytes']):
        raise ValueError('Typed symbol extents differ')
    return out, layout


def worker(plan, out, layout):
    pins = plan['files'];state = Path(plan['state_output']).resolve()
    real_popen = subprocess.Popen
    holder = {'meta': {'original_fatal_seen': False, 'healthy_polling_added': False,
                       'debugger_used': False, 'firmware_pass_claimed': False}}
    reference = json.loads(Path(pins['original_launch']['path']).read_text())['argv']
    def launch(command, *args, **kwargs):
        if time.perf_counter() >= float(os.environ['SPI_RESET_BODY_DEADLINE']):
            raise TimeoutError('Owner body deadline reached; no QEMU launched')
        if 'process' in holder or Path(command[0]).resolve() != Path(pins['qemu']['path']).resolve():
            raise ValueError('Only the one pinned QEMU child may launch')
        if command.count('-serial') != 1 or command[command.index('-serial') + 1] != 'file:' + str(state / plan['uart_filename']):
            raise ValueError('Actual ordinary UART path differs')
        actual = reset.policy_command(command, reference)
        reset.save(out / 'constructed-original-argv.json', command)
        reset.save(out / 'actual-child-argv.json', actual)
        process = real_popen(actual, *args, **kwargs);holder['process'] = process
        reset.save(out / 'owned-qemu.json', {'pid': process.pid, 'observed_utc': reset.utc()})
        return process
    runner = Path(pins['runner']['path']);app = runner.parents[2]
    sys.path[:0] = [str(runner.parent), str(app / 'qemu'), str(app / 'tools')]
    spec = importlib.util.spec_from_file_location('pinned_ordinary_controller', runner)
    controller = importlib.util.module_from_spec(spec);spec.loader.exec_module(controller)
    helper, runtime = controller.helper, controller.runtime
    old_assert, old_qmp, old_phase, old_argv = helper.assert_engine_uart, runtime.QMP, spi.saved_uart_fault_phase, sys.argv
    def shared_factory(*args, **kwargs):
        if holder.get('qmp') is not None:raise ValueError('One original QMP connection required')
        holder['qmp'] = reset.SharedQMP(old_qmp(*args, **kwargs))
        return holder['qmp']
    def explicit_uart_phase(directory):
        if Path(directory).resolve() != state:raise ValueError('Wrong capture directory')
        try:
            with (state / plan['uart_filename']).open('rb') as stream:raw = stream.read(16 * 1024 * 1024 + 1)
            if len(raw) > 16 * 1024 * 1024:raise ValueError('UART exceeds bound')
            return spi.uart_fault_phase(raw.decode(errors='replace'))
        except (OSError, ValueError):
            return {'fault_ownership_validity': 'unproven', 'reason': 'explicit-uart-unavailable-or-oversize'}
    def observed_assert(text):
        try:return old_assert(text)
        except RuntimeError:
            if not holder['meta']['original_fatal_seen'] and re.search(r'Guru Meditation|assert failed|abort\(\)', text):
                holder['meta'].update(original_fatal_seen=True, panic_marker_seen=True)
                try:
                    qmp = holder['qmp']
                    with qmp.bounded(min(time.perf_counter() + 15, float(os.environ['SPI_RESET_BODY_DEADLINE']))):
                        reset.observe_after_fatal(qmp, state, layout, holder['meta'])
                except Exception as error:holder['meta']['observer_error_type'] = type(error).__name__
            raise  # The identical exception reaches the unchanged ordinary REPORT/exit1 path.
    code = 1;error = None;cleanup_error = None
    try:
        helper.assert_engine_uart = observed_assert;runtime.QMP = shared_factory
        spi.saved_uart_fault_phase = explicit_uart_phase;subprocess.Popen = launch
        sys.argv = [str(runner), *plan['original_runner_args']]
        code = controller.main()
    except Exception as failure:error = type(failure).__name__
    finally:
        helper.assert_engine_uart = old_assert;runtime.QMP = old_qmp
        spi.saved_uart_fault_phase = old_phase;subprocess.Popen = real_popen;sys.argv = old_argv
        process = holder.get('process')
        if process is not None and process.poll() is None:
            try:process.kill();process.wait(timeout=2)
            except (OSError, subprocess.SubprocessError) as failure:cleanup_error = type(failure).__name__
    report_path = state / 'REPORT.json'
    report = json.loads(report_path.read_text()) if report_path.exists() else {}
    if holder['meta']['original_fatal_seen']:
        status = ('firmware-failed-' + holder['meta'].get('capture', holder['meta'].get('status_wait', 'observation-unavailable'))
                  if code == 1 and report.get('passed') is False and report.get('error')
                  else 'original-fatal-not-preserved')
    elif code == 0 and report.get('passed') is True and report.get('exit_code') == 0:
        status = 'bounded-reset-policy-non-reproduction'
    else:status = 'observer-or-controller-incomplete'
    result = {'diagnostic_status': status, 'original_controller_exit': code, 'original_report': report,
              'observer': holder['meta'], 'error_type': error, 'cleanup_error_type': cleanup_error,
              'firmware_pass_claimed': False,
              'inputs_unchanged': all(reset.digest(row['path']) == row['sha256'] for row in pins.values())}
    reset.save(out / 'worker-result.json', result)
    return 0 if status == 'bounded-reset-policy-non-reproduction' and result['inputs_unchanged'] and not error and not cleanup_error else 1


if __name__ == '__main__':
    reset.preflight = preflight
    reset.worker = worker
    raise SystemExit(reset.main(entrypoint=__file__))
