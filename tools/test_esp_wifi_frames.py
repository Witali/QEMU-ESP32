#!/usr/bin/env python3
"""Build/run native Wi-Fi frame tests with an existing QEMU configuration."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', required=True, type=Path)
    parser.add_argument('--cc', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    build, cc, output = args.build.resolve(), args.cc.resolve(), args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    root = Path(__file__).resolve().parents[1]
    commands = json.loads((build / 'compile_commands.json').read_text())
    entry = next(row for row in commands if row['file'].endswith('/esp32c3_wifi_frame.c'))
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
    source = root / 'tests/unit/test-esp32c3-wifi-frame.c'
    products = []
    # QEMU explicitly rejects NDEBUG builds. Exercise supported optimization
    # modes; the test checks and production length guards are ordinary code.
    for name, extra in (('ordinary', ['-O0']), ('optimized', ['-O2'])):
        executable = output / (name + ('.exe' if os.name == 'nt' else ''))
        command = [str(cc), *flags, *extra, str(source), '-o', str(executable)]
        result = subprocess.run(command, cwd=build, env=env, capture_output=True, text=True, timeout=120)
        (output / (name + '-build.log')).write_text(result.stdout + result.stderr)
        result.check_returncode()
        result = subprocess.run([str(executable)], env=env, capture_output=True, text=True, timeout=30)
        (output / (name + '.log')).write_text(result.stdout + result.stderr)
        result.check_returncode()
        print(result.stdout, end='')
        products.append({'mode': name, 'sha256': hashlib.sha256(executable.read_bytes()).hexdigest()})
    pins = {str(p.relative_to(root)): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in (source, Path(__file__), root / 'hw/net/esp32c3_wifi_frame.c',
                      root / 'hw/net/esp32c3_wifi_frame.h', root / 'hw/net/esp32c3_wifi_80211.h')}
    (output / 'report.json').write_text(json.dumps({'passed': True, 'products': products,
                                                   'sources': pins}, indent=2) + '\n')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
