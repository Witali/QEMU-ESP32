#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run production GDMA callback tests with bounded mock I/O at -O0 and -O2."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--cc', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    build, cc = args.build.resolve(strict=True), args.cc.resolve(strict=True)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    source = root / 'tests/unit/test-esp-gdma.c'
    inputs = [source, Path(__file__).resolve(), root / 'hw/dma/esp_gdma.c',
              root / 'include/hw/dma/esp_gdma.h']
    pins = {str(p.relative_to(root)): digest(p) for p in inputs}
    commands = json.loads((build / 'compile_commands.json').read_text())
    entry = next(row for row in commands
                 if row['file'].replace('\\', '/').endswith('/esp_gdma.c'))
    original = shlex.split(entry['command'])
    flags, at = [], 1
    while at < len(original):
        arg = original[at]
        if arg in ('-o', '-MF', '-MQ', '-MT'):
            at += 2
            continue
        if arg not in ('-MD', '-MMD', '-c', '-Dmain=SDL_main', entry['file']):
            flags.append(arg)
        at += 1
    env = dict(os.environ)
    env['PATH'] = str(cc.parent) + os.pathsep + env.get('PATH', '')
    products = []
    for mode, optimization in (('ordinary', '-O0'), ('optimized', '-O2')):
        executable = output / ('test-esp-gdma-' + mode +
                               ('.exe' if os.name == 'nt' else ''))
        command = [str(cc), *flags, optimization, '-ffunction-sections',
                   '-fdata-sections', '-fno-asynchronous-unwind-tables',
                   '-fno-unwind-tables', str(source), '-Wl,--gc-sections',
                   '-lglib-2.0', '-o', str(executable)]
        for action, argv, timeout in (('build', command, 120),
                                      ('run', [str(executable)], 30)):
            result = subprocess.run(argv, cwd=build, env=env, capture_output=True,
                                    text=True, timeout=timeout)
            log = output / f'{mode}-{action}.log'
            log.write_text(result.stdout + result.stderr)
            if result.returncode:
                raise RuntimeError(f'{mode} {action} failed; see {log}')
            if action == 'run':
                print(result.stdout, end='')
        products.append({'mode': mode, 'sha256': digest(executable)})
    if pins != {str(p.relative_to(root)): digest(p) for p in inputs}:
        raise RuntimeError('GDMA verification inputs changed')
    (output / 'report.json').write_text(json.dumps(
        {'passed': True, 'sources': pins, 'products': products,
         'verification': 'bounded mock RAM; no guest payload or live hang'},
        indent=2) + '\n')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
