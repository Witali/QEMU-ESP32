#!/usr/bin/env python3
"""Run the two frozen images serially through the unchanged functional suite.

All raw output stays in a fresh ignored local directory. No QEMU build or model
mutation. A failed first case does not suppress the baseline comparison.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

sys.dont_write_bytecode = True
APP = Path('D:/Work/Powermanga-ESP32-CYD')
PAL = APP / '.worktree/flash-palette-ram'
BASE = APP / '.worktree/audio-board-integration/build/powermanga-hybrid/qemu/sp63-size-hints-01'
PIN = {
    'candidate-flash': '99800af978bd91bce6099f783f8ac461176899d5d2248d18667ae69b30ee6e43',
    'candidate-elf': 'a824bdfcc7a93af668ecd56008f1d7cc039fb53eaf2dce76dbb1503ebbd939f7',
    'baseline-flash': 'a050ebe193edf3847d0af3ddeb395c5aeca9e80e88d691fa4f045e949a4a8684',
    'baseline-elf': 'e36061ef3571bd276d627c7f5acb63a2bbc314f67a7d68436c3823754cca3a9b',
    'qemu': 'b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf',
    'sd': '53a067f10f2945d322c27f571037c2a66a16a309f238556f069af5f489147c2a',
    'runner': '2173441891f9768ffd2f50e7ebb5e4968857ad54a988e4aab091beb32d5c54e4',
    'predicates': '98505b7b3fbbbfd086a99da0f4319382b5bdf497c402aff4772c76d84defdc61',
    'shutdown': '400f551db5d9d163b73536ee29b82604541e764c8df0fb646faaf452b58f5601',
}


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(chunk)
    return h.hexdigest()


def save(path, value):
    path.write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')


def normalize(run):
    result = dict(run)
    command = list(result['command'])
    for flag in ('-qmp', '-serial'):
        command[command.index(flag) + 1] = '<case-local>'
    for index, value in enumerate(command):
        if value.startswith('file=') and ',if=mtd,' in value:
            command[index] = '<case-flash>'
    result['command'] = command
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    if output.exists():
        raise ValueError('Fresh output required; earlier controls must be preserved')
    queue = PAL / 'build/powermanga-hybrid/host/palette-qemu-01/queue.json'
    frozen = next(row for row in json.loads(queue.read_text()) if row['name'] == 'candidate-functional')
    argv = frozen['argv'][2:]
    runner = Path(frozen['argv'][1])
    observer = Path(__file__).with_name('observe_spi_curcs.py').resolve()
    candidate = Path(argv[argv.index('--flash') + 1]).parent.parent
    builds = {'candidate': candidate, 'baseline': BASE}
    files = {f'{name}-{kind}': build / relative
             for name, build in builds.items()
             for kind, relative in [('flash', 'package/flash.bin'), ('elf', 'powermanga_cyd2usb.elf'),
                                    ('manifest', 'package/manifest.json')]}
    files.update(qemu=Path(argv[argv.index('--qemu-executable') + 1]),
                 sd=Path(argv[argv.index('--sd-image') + 1]), runner=runner,
                 predicates=runner.with_name('original_engine_test.py'),
                 shutdown=runner.with_name('work_shutdown.py'), observer=observer,
                 supervisor=Path(__file__).resolve(), queue=queue)
    for name in ('cyd_board.py', 'sd_timing.py'):
        files[name] = runner.with_name(name)
    files['sd_image.py'] = runner.with_name('sd_image.py')
    files['build_original_resources.py'] = PAL / 'tools/build_original_resources.py'
    before = {name: digest(path) for name, path in files.items()}
    if any(before[name] != value for name, value in PIN.items()):
        raise ValueError('Frozen input hash mismatch; no target launched')
    output.mkdir(parents=True)
    save(output / 'input-pins.json', {'sha256': before, 'paths': {k: str(v) for k, v in files.items()},
                                    'per_case_timeout_s': frozen['timeout_s']})
    rows = []
    env = os.environ.copy()
    env['PYTHONDONTWRITEBYTECODE'] = '1'
    for name, build in builds.items():
        forwarded = list(argv)
        forwarded[forwarded.index('--flash') + 1] = str(files[name + '-flash'])
        state = output / name
        forwarded[forwarded.index('--state-directory') + 1] = str(state)
        command = [sys.executable, '-B', str(observer), '--runner', str(runner),
                   '--elf', str(files[name + '-elf']), '--', *forwarded]
        save(output / (name + '-invocation.json'), command)
        print(json.dumps({'case': name, 'event': 'starting'}), flush=True)
        started = time.monotonic()
        row = {'case': name, 'timed_out': False}
        with (output / (name + '-controller.log')).open('wb') as log:
            process = subprocess.Popen(command, stdout=log, stderr=log, env=env,
                                       creationflags=subprocess.CREATE_NO_WINDOW)
            try:
                while process.poll() is None:
                    if time.monotonic() - started >= frozen['timeout_s']:
                        row['timed_out'] = True
                        break
                    try:
                        process.wait(timeout=30)
                    except subprocess.TimeoutExpired:
                        text = (state / 'uart.log').read_text(errors='replace') if (state / 'uart.log').exists() else ''
                        ticks = re.findall(r'Original state tick=(\d+)', text)
                        phases = re.findall(r'Original progression checkpoint updates=(\d+)(?= level=)', text)
                        print(json.dumps({'case': name, 'event': 'progress',
                                          'host_s': round(time.monotonic() - started, 1),
                                          'last_tick': int(ticks[-1]) if ticks else None,
                                          'progression_updates': int(phases[-1]) if phases else None}), flush=True)
            finally:
                if process.poll() is None:
                    subprocess.run(['taskkill', '/PID', str(process.pid), '/T', '/F'],
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
                    process.wait(timeout=10)
        row.update(exit_code=process.returncode, host_s=round(time.monotonic() - started, 6))
        for key, filename in [('report', 'report.json'), ('observer', 'fatal-observer.json')]:
            if (state / filename).exists():
                row[key] = json.loads((state / filename).read_text())
        rows.append(row)
        save(output / 'pair-results.json', {'cases': rows, 'finished': False})
        print(json.dumps({'case': name, 'event': 'terminal', 'exit_code': row['exit_code'],
                          'host_s': row['host_s'], 'fatal': row.get('observer', {}).get('fatal_seen')}), flush=True)
        if any(digest(path) != before[key] for key, path in files.items()):
            raise RuntimeError('Input changed; second case must not silently use changed inputs')
    after = {name: digest(path) for name, path in files.items()}
    runs = [json.loads((output / name / 'run.json').read_text()) for name in builds]
    equal = normalize(runs[0]) == normalize(runs[1])
    result = {'cases': rows, 'finished': True, 'inputs_unchanged': before == after,
              'equivalent_launch_settings': equal, 'after_sha256': after}
    save(output / 'pair-results.json', result)
    if not equal:
        raise RuntimeError('Case launch settings differ beyond image/output/port')
    return 0 if all(row['exit_code'] == 0 and row.get('report', {}).get('passed') for row in rows) else 1


if __name__ == '__main__':
    raise SystemExit(main())
