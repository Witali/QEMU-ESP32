#!/usr/bin/env python3
"""Check a local frozen SPI replay plan; execute only after a host handoff."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time

sys.dont_write_bytecode = True


def digest(path):
    value = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            value.update(chunk)
    return value.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--plan', required=True, type=Path)
    parser.add_argument('--execute', action='store_true', help='Requires an explicitly released host window')
    args = parser.parse_args()
    plan = json.loads(args.plan.read_text())
    task = Path(__file__).resolve().parents[1]
    output = Path(plan['output']).resolve()
    state = output / 'state'
    if not output.is_relative_to((task / '.build').resolve()) or output.exists():
        raise ValueError('A fresh task-local ignored output is required')
    if plan['outer_deadline_s'] != 1400:
        raise ValueError('Preserve the original outer deadline')
    pins = plan['files']
    if any(digest(row['path']) != row['sha256'] for row in pins.values()):
        raise ValueError('Frozen input mismatch; no process launched')
    if Path(pins['supervisor']['path']).resolve() != Path(__file__).resolve():
        raise ValueError('Supervisor provenance mismatch')
    command = [sys.executable, '-B', pins['observer']['path'], '--runner', pins['runner']['path'],
               '--elf', pins['elf']['path'], '--', *plan['original_runner_args']]
    forwarded = plan['original_runner_args']
    if Path(forwarded[forwarded.index('--state-directory') + 1]).resolve() != state:
        raise ValueError('Output arguments differ from plan')
    if not args.execute:
        print(json.dumps({'prepared_only': True, 'inputs_checked': len(pins), 'case': plan['case'],
                          'outer_deadline_s': plan['outer_deadline_s']}))
        return 0
    output.mkdir(parents=True, exist_ok=False)
    (output / 'command.json').write_text(json.dumps(command, indent=2) + '\n')
    environment = os.environ.copy()
    environment['PYTHONDONTWRITEBYTECODE'] = '1'
    started = time.monotonic()
    result = {'case': plan['case'], 'plan_sha256': digest(args.plan), 'timed_out': False}
    with (output / 'controller.log').open('wb') as log:
        process = subprocess.Popen(command, stdout=log, stderr=log, env=environment,
                                   creationflags=subprocess.CREATE_NO_WINDOW)
        (output / 'owned-controller.json').write_text(json.dumps({'pid': process.pid}) + '\n')
        try:
            process.wait(timeout=plan['outer_deadline_s'])
        except subprocess.TimeoutExpired:
            result['timed_out'] = True
        finally:
            if process.poll() is None:
                subprocess.run(['taskkill', '/PID', str(process.pid), '/T', '/F'], check=True,
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                process.wait(timeout=10)
    result.update(exit_code=process.returncode, host_seconds=time.monotonic() - started,
                  inputs_unchanged=all(digest(row['path']) == row['sha256'] for row in pins.values()))
    for key, filename in [('original_report', 'report.json'), ('observer', 'fatal-observer.json')]:
        if (state / filename).exists():
            result[key] = json.loads((state / filename).read_text())
    if (state / 'spi-post-fatal.json').exists():
        snapshot = json.loads((state / 'spi-post-fatal.json').read_text())
        result['uart_fault_phase'] = snapshot.get('uart_fault_phase', {
            'fault_ownership_validity': 'unproven', 'reason': 'phase-metadata-missing'})
    (output / 'terminal.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({'case': plan['case'], 'exit_code': result['exit_code'],
                      'timed_out': result['timed_out'], 'inputs_unchanged': result['inputs_unchanged']}))
    return process.returncode if result['inputs_unchanged'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
