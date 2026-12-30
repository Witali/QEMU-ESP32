#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Build/run production ESP RGB callback tests using an existing QEMU build.

Native checks use no guest or installed runtime. Checked copy/clear shims fail
before any out-of-range host write. Optional integration uses CPU-stopped QTest.
Requires GCC/Clang, pixman and a linker supporting --gc-sections, as with the
native Wi-Fi callback tests.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import socket
import subprocess


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check_display(qemu, rom, output):
    from test_esp32_clock_stall import need, qmp
    from test_esp32_idf6_compat import StoppedQTest

    results = []
    for machine in ('esp32', 'esp32s3'):
        folder = output / machine
        folder.mkdir()
        vm, quit_ok = None, False
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            listener.listen(1)
            listener.settimeout(5)
            command = [str(qemu), '-M', machine, '-L', str(rom),
                       '-accel', 'qtest', '-S', '-display', 'none',
                       '-nic', 'none', '-serial', 'none', '-monitor', 'none',
                       '-qtest', 'stdio', '-qtest-log', 'none', '-qmp',
                       f'tcp:127.0.0.1:{listener.getsockname()[1]}']
            try:
                vm = StoppedQTest(command, folder)
                need(vm.read(0x21000018) == 32, 'Initial RGB format')
                conn, _ = listener.accept()
                with conn, conn.makefile('rwb') as stream:
                    conn.settimeout(5)
                    need('QMP' in json.loads(stream.readline(65536)), 'QMP greeting')
                    qmp(stream, 'qmp_capabilities')
                    for bpp in (16, 32):
                        vm.write(0x21000004, (11 << 16) | 10)
                        vm.write(0x21000018, bpp)
                        vm.command(f'memset 0x20000000 {11 * 10 * (bpp // 8)} 0xff')
                        vm.write(0x21000008, 0)
                        vm.write(0x2100000c, (11 << 16) | 10)
                        vm.write(0x21000010, 0)
                        vm.write(0x21000014, 1)
                        image = folder / f'{bpp}-bpp.ppm'
                        qmp(stream, 'screendump', filename=str(image))
                        parts = image.read_bytes().split(b'\n', 3)
                        need(parts[:3] == [b'P6', b'11 10', b'255'], 'RGB image geometry')
                        # This checkout's ppm_save writes pixman's padded RGB24
                        # stride. Check visible pixels separately from padding.
                        row_stride = (11 * 3 + 3) & ~3
                        need(len(parts[3]) == row_stride * 10, 'QMP PPM row stride')
                        pixels = b''.join(parts[3][y * row_stride:y * row_stride + 33]
                                          for y in range(10))
                        need(pixels == b'\xff' * (11 * 10 * 3), 'RGB pixel/row layout')
                        need(vm.read(0x21000014) == 0, 'RGB update consumption')
                        qmp(stream, 'system_reset')
                        need(vm.read(0x21000004) == ((800 << 16) | 600), 'RGB reset window')
                        need(vm.read(0x21000018) == bpp, 'RGB reset format preservation')
                        reset_image = folder / f'{bpp}-reset.ppm'
                        qmp(stream, 'screendump', filename=str(reset_image))
                        need(reset_image.read_bytes().split(b'\n', 3)[:3] ==
                             [b'P6', b'800 600', b'255'], 'RGB reset surface geometry')
                        results.append({'machine': machine, 'bpp': bpp,
                                        'image_sha256': digest(image),
                                        'reset_image_sha256': digest(reset_image)})
                    qmp(stream, 'quit')
                    quit_ok = vm.proc.wait(timeout=5) == 0
                    need(quit_ok, 'RGB fixture shutdown')
            finally:
                if vm:
                    vm.close(expected_exit=quit_ok)
                    need(not vm.errors and vm.eof.is_set(), 'RGB fixture cleanup')
        print(f'PASS {machine}: RGB565/XRGB8888 drawing and reset')
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--cc', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--qemu', type=Path, help='Also check ESP32/S3 display integration')
    parser.add_argument('--rom-dir', type=Path, help='ROM directory for --qemu')
    args = parser.parse_args()
    if bool(args.qemu) != bool(args.rom_dir):
        parser.error('--qemu and --rom-dir must be supplied together')
    build = args.build.resolve(strict=True)
    cc = args.cc.resolve(strict=True)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    root = Path(__file__).resolve().parents[1]
    source = root / 'tests/unit/test-esp-rgb.c'
    inputs = [source, Path(__file__).resolve(), root / 'hw/display/esp_rgb.c',
              root / 'include/hw/display/esp_rgb.h']
    if args.qemu:
        qemu, rom = args.qemu.resolve(strict=True), args.rom_dir.resolve(strict=True)
        inputs += [root / 'tools' / name for name in
                   ('test_esp32_clock_stall.py', 'test_esp32_idf6_compat.py')]
        inputs.append(root / 'ui/ui-qmp-cmds.c')
        runtime_pins = {str(p): digest(p) for p in [qemu, *(rom / n for n in
                        ('esp32-v3-rom.bin', 'esp32-v3-rom-app.bin',
                         'esp32s3_rev0_rom.bin'))]}
    pins = {str(p.relative_to(root)): digest(p) for p in inputs}
    commands = json.loads((build / 'compile_commands.json').read_text())
    entry = next(row for row in commands
                 if row['file'].replace('\\', '/').endswith('/esp_rgb.c'))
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
        executable = output / ('test-esp-rgb-' + mode +
                               ('.exe' if os.name == 'nt' else ''))
        # Omit unused QOM setup at -O0 on MinGW without retaining it through
        # COFF unwind metadata. These flags affect only the standalone test.
        command = [str(cc), *flags, optimization, '-ffunction-sections',
                   '-fdata-sections', '-fno-asynchronous-unwind-tables',
                   '-fno-unwind-tables', str(source), '-Wl,--gc-sections',
                   '-lpixman-1', '-lglib-2.0', '-o', str(executable)]
        result = subprocess.run(command, cwd=build, env=env,
                                capture_output=True, text=True, timeout=120)
        (output / (mode + '-build.log')).write_text(result.stdout + result.stderr)
        if result.returncode:
            raise RuntimeError(f'{mode} build failed; see {output / (mode + "-build.log")}')
        result = subprocess.run([str(executable)], env=env, capture_output=True,
                                text=True, timeout=30)
        (output / (mode + '.log')).write_text(result.stdout + result.stderr)
        if result.returncode:
            raise RuntimeError(f'{mode} test failed; see {output / (mode + ".log")}')
        print(result.stdout, end='')
        products.append({'mode': mode, 'sha256': digest(executable)})
    display = check_display(qemu, rom, output) if args.qemu else []
    if args.qemu and any(digest(Path(p)) != pin for p, pin in runtime_pins.items()):
        raise RuntimeError('QEMU/ROM input changed during verification')
    after = {str(p.relative_to(root)): digest(p) for p in inputs}
    if after != pins:
        raise RuntimeError('RGB test inputs changed during verification')
    (output / 'report.json').write_text(json.dumps(
        {'passed': True, 'products': products, 'sources': pins,
         'display': display, 'runtime_inputs': runtime_pins if args.qemu else {},
         'verification': 'production callbacks with checked host writes'},
        indent=2) + '\n')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
