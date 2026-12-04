#!/usr/bin/env python3
"""Run only the synthetic ESP-IDF SDSPI fixture; measure guest esp_timer values."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import time

from sdspi_fixture import make_image
from test_esp32_sdspi_latency import summary

if not __debug__:
    raise RuntimeError('Run this verification fixture without Python -O')


def fact(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'guest-build', 'out'):
        parser.add_argument('--' + name, required=True)
    parser.add_argument('--profile', choices=('zero', 'fixed', 'jitter'), default='fixed')
    parser.add_argument('--wire', choices=('on', 'off'), default='on')
    parser.add_argument('--clock', choices=('icount', 'realtime'), default='icount')
    args = parser.parse_args()
    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=False)
    build = Path(args.guest_build).resolve(strict=True)
    source = Path(__file__).resolve().parent.parent
    qemu = Path(args.qemu).resolve(strict=True)
    image = out / 'public-fat16.img'
    fixture = make_image(image)
    flash = out / 'synthetic-firmware.bin'
    flash_bytes = bytearray(b'\xff' * (4 * 1024 * 1024))
    layout = json.loads((build / 'flasher_args.json').read_text())
    guest_inputs = [build / 'sdkconfig', build / 'sdspi_latency.elf']
    for offset, relative in layout['flash_files'].items():
        path = build / relative
        data = path.read_bytes()
        start = int(offset, 0)
        assert start + len(data) <= len(flash_bytes)
        flash_bytes[start:start + len(data)] = data
        guest_inputs.append(path)
    flash.write_bytes(flash_bytes)
    props = {} if args.profile == 'zero' else {
        'read-latency-ns': 120000, 'sequential-read-latency-ns': 30000}
    if args.profile == 'jitter':
        props.update({'read-jitter-ns': 10000, 'read-tail-ns': 200000,
                      'read-tail-ppm': 100000, 'latency-seed': 7})
    command = [str(qemu), '-M', f'esp32,sdspi=on,sdspi-timing={args.wire},audiodev=quiet',
               '-accel', 'tcg,thread=single', '-smp', '2',
               '-L', str(Path(args.rom_dir).resolve()),
               '-drive', f'file={flash},if=mtd,format=raw,snapshot=on',
               '-drive', f'file={image},if=sd,format=raw,snapshot=on',
               '-nic', 'none', '-audiodev', 'none,id=quiet', '-display', 'none',
               '-serial', 'stdio', '-monitor', 'none']
    if args.clock == 'icount':
        command += ['-icount', 'shift=3,align=off,sleep=off']
    for key, value in props.items():
        command += ['-global', f'ssi-sd.{key}={value}']
    inputs = [qemu, image, flash, Path(__file__).resolve()] + guest_inputs
    inputs += [source / relative for relative in (
        'hw/ssi/esp32_spi.c', 'hw/sd/ssi-sd.c', 'hw/xtensa/esp32.c',
        'hw/sd/sd.c', 'hw/ssi/ssi.c',
        'include/hw/ssi/esp32_spi.h', 'tools/sdspi_fixture.py',
        'tests/esp32_sdspi_latency/main/main.c', 'tests/esp32_sdspi_latency/sdkconfig.defaults')]
    inputs += [Path(args.rom_dir).resolve() / name for name in
               ('esp32-v3-rom.bin', 'esp32-v3-rom-app.bin')]
    before = {str(path): fact(path) for path in inputs}
    report = dict(passed=False, command=command, fixture=fixture, inputs=before,
                  profile=props, clock=args.clock, unit='guest esp_timer microseconds',
                  hardware_calibrated=False, cpu_cycle_accurate=False)
    log = out / 'guest.log'
    errorlog = out / 'qemu-stderr.log'
    with log.open('wb') as output, errorlog.open('wb') as errors:
        process = subprocess.Popen(command, stdout=output, stderr=errors,
                                   creationflags=subprocess.CREATE_NO_WINDOW if sys.platform == 'win32' else 0)
        try:
            deadline = time.monotonic() + 120
            while time.monotonic() < deadline:
                if log.stat().st_size > 4 * 1024 * 1024 or errorlog.stat().st_size > 4 * 1024 * 1024:
                    raise RuntimeError('Fixture output bound')
                raw = log.read_text(errors='replace')
                if 'SDSPI_PASS bytes=262144 sectors=1024' in raw:
                    break
                if process.poll() is not None:
                    raise RuntimeError(f'QEMU exited ({process.returncode}); inspect {errorlog}')
                if any(text in raw for text in ('abort() was called', 'Guru Meditation', 'assert failed')):
                    raise RuntimeError('Guest failed; inspect fixture guest.log')
                time.sleep(0.1)
            else:
                raise RuntimeError('Guest fixture deadline')
            frequencies = (10000, 20000, 40000, 80000)
            for khz in frequencies:
                assert f'FAT_SHA256 {khz} {fixture["payload_sha256"]}' in raw, 'FAT file hash differs'
                assert f'SDSPI_FREQ_PASS {khz}' in raw, 'Frequency test incomplete'
            samples = re.findall(r'SDSPI_SAMPLE (\d+) (sequential|random) (\d+) (\d+)', raw)
            assert len(samples) == 1024, 'Incomplete sample set'
            for khz in frequencies:
                for mode in ('sequential', 'random'):
                    assert sorted(int(i) for k, m, i, _ in samples if int(k) == khz and m == mode) == list(range(128))
            report.update(spi_khz=frequencies,
                          samples=[dict(khz=int(k), mode=m, index=int(i), us=int(v)) for k, m, i, v in samples],
                          timing_us={str(khz): {mode: summary([int(v) for k, m, _, v in samples
                                                               if int(k) == khz and m == mode])
                                               for mode in ('sequential', 'random')}
                                     for khz in frequencies})
            if args.wire == 'on' and args.clock == 'icount':
                for mode in ('sequential', 'random'):
                    means = [report['timing_us'][str(khz)][mode]['mean'] for khz in frequencies]
                    assert all(a > b for a, b in zip(means, means[1:])), 'SPI frequency scaling failed'
            report['passed'] = True
        finally:
            if process.poll() is None:
                process.terminate()
            process.wait(timeout=5)
            report['owner_stopped_after_fixture'] = report['passed']
            report['inputs_unchanged'] = before == {str(path): fact(path) for path in inputs}
            report['passed'] = report['passed'] and report['inputs_unchanged']
            (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({key: report[key] for key in ('passed', 'spi_khz', 'clock', 'timing_us')}))


if __name__ == '__main__':
    main()
