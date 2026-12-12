#!/usr/bin/env python3
"""Check a pinned 300-second frame diagnostic; execute only in a released slot."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import time
from run_spi_capture_plan import digest
from observe_spi_frame import check_args

sys.dont_write_bytecode = True


def normalized_launch(value):
    result = dict(value);argv = list(result['argv'])
    for flag in ('-serial', '-qmp'):
        argv[argv.index(flag) + 1] = '<case-local>'
    result['argv'] = argv
    return result


def case_passed(code, report, unchanged, same_launch, timed_out):
    return bool(code == 0 and report.get('passed') is True and report.get('error') is None
                and report.get('exit_code') == 0 and unchanged and same_launch and not timed_out)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--plan', type=Path, required=True);p.add_argument('--execute', action='store_true')
    a = p.parse_args();plan = json.loads(a.plan.read_text());pins = plan['files']
    task = Path(__file__).resolve().parents[1];output = Path(plan['output']).resolve()
    if output.exists() or not output.is_relative_to(task / '.build'):
        raise ValueError('Fresh task-local outer output required')
    if plan['case'] != 'music-off' or plan['outer_deadline_s'] != 300:
        raise ValueError('Preserve the original one-case 300-second scope')
    if any(digest(row['path']) != row['sha256'] for row in pins.values()):
        raise ValueError('Frozen source/input mismatch; no process launched')
    if Path(pins['supervisor']['path']).resolve() != Path(__file__).resolve():
        raise ValueError('Supervisor source mismatch')
    frame_output = check_args(plan['original_runner_args'], Path(pins['elf']['path']))
    if frame_output != Path(plan['frame_output']).resolve() or frame_output.exists():
        raise ValueError('Original frame output must be fresh and exact')
    command = [sys.executable, '-B', pins['adapter']['path'], '--runner', pins['runner']['path'],
               '--elf', pins['elf']['path'], '--capture-directory', str(output / 'state'),
               '--', *plan['original_runner_args']]
    if not a.execute:
        print(json.dumps({'prepared_only': True, 'inputs_checked': len(pins), 'case': 'music-off',
                          'outer_deadline_s': 300}));return 0
    output.mkdir(parents=True)
    (output / 'command.json').write_text(json.dumps(command, indent=2) + '\n')
    (output / 'owned-supervisor.json').write_text(json.dumps({'pid': os.getpid()}) + '\n')
    (output / 'input-pins.json').write_text(json.dumps(plan, indent=2) + '\n')
    result = {'case': 'music-off', 'plan_sha256': digest(a.plan), 'timed_out': False}
    started = time.monotonic();env = os.environ.copy();env['PYTHONDONTWRITEBYTECODE'] = '1'
    with (output / 'controller.log').open('wb') as log:
        process = subprocess.Popen(command, stdout=log, stderr=log, env=env,
                                   creationflags=subprocess.CREATE_NO_WINDOW)
        (output / 'owned-controller.json').write_text(json.dumps({'pid': process.pid}) + '\n')
        try:process.wait(timeout=295)  # final five seconds belong to owned cleanup
        except subprocess.TimeoutExpired:result['timed_out'] = True
        finally:
            if process.poll() is None:
                subprocess.run(['taskkill', '/PID', str(process.pid), '/T', '/F'], check=True,
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                               timeout=max(.01, 300 - (time.monotonic() - started)))
                process.wait(timeout=max(.01, 300 - (time.monotonic() - started)))
    report_path = frame_output / 'REPORT.json'
    report = json.loads(report_path.read_text()) if report_path.exists() else {}
    launch_path = frame_output / 'LAUNCH.json';same = False
    if launch_path.exists():
        old = json.loads(Path(pins['original_launch']['path']).read_text())
        same = normalized_launch(json.loads(launch_path.read_text())) == normalized_launch(old)
    unchanged = all(digest(row['path']) == row['sha256'] for row in pins.values())
    result.update(controller_exit_code=process.returncode, host_seconds=time.monotonic()-started,
                  inputs_unchanged=unchanged, same_original_launch=same, original_report=report)
    meta = output / 'state/fatal-observer.json'
    if meta.exists():result['observer'] = json.loads(meta.read_text())
    result['passed'] = case_passed(process.returncode, report, unchanged, same, result['timed_out'])
    (output / 'terminal.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({k: result[k] for k in ('passed', 'controller_exit_code', 'timed_out',
                                           'inputs_unchanged', 'same_original_launch')}))
    return 0 if result['passed'] else 1


if __name__ == '__main__':raise SystemExit(main())
