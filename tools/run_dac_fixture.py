#!/usr/bin/env python3
"""Verify the stock IDF DAC driver recycles, drains and recreates channels."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import socket
import subprocess
import sys
import time
import wave

sys.dont_write_bytecode = True
from test_esp32_i2s_dac import QMP, digest
from test_esp32_dac_timeline import metrics

if not __debug__:
    raise RuntimeError('Run this verification fixture without Python -O')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'guest-build', 'out'):
        parser.add_argument('--' + name, required=True, type=Path)
    parser.add_argument('--icount-shift', type=int, choices=range(11),
                        help='Use deterministic virtual time instead of host-paced TCG')
    parser.add_argument('--icount-sleep', choices=('on', 'off'), default='off')
    parser.add_argument('--dac-timeline', action='store_true',
                        help='Verify fresh conversions independently of rendered last-code holds')
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    build, qemu = args.guest_build.resolve(strict=True), args.qemu.resolve(strict=True)
    flash = out / 'synthetic-firmware.bin'
    image = bytearray(b'\xff' * (4 * 1024 * 1024))
    inputs = [qemu, build / 'sdkconfig', build / 'dac_continuous_probe.elf', Path(__file__).resolve()]
    layout = json.loads((build / 'flasher_args.json').read_text())
    for offset, relative in layout['flash_files'].items():
        path = build / relative
        data = path.read_bytes()
        start = int(offset, 0)
        assert start + len(data) <= len(image)
        image[start:start + len(data)] = data
        inputs.append(path)
    flash.write_bytes(image)
    inputs.append(flash)
    before = {str(path): digest(path) for path in inputs}
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        port = listener.getsockname()[1]
    wav, uart = out / 'audio.wav', out / 'uart.log'
    command = [str(qemu), '-M', 'esp32,dac-rate=22050,dac-volume=50,audiodev=probe',
               '-accel', 'tcg,thread=single', '-smp', '2', '-L', str(args.rom_dir.resolve()),
               '-drive', f'file={flash},if=mtd,format=raw,snapshot=on',
               '-nic', 'none', '-display', 'none', '-monitor', 'none',
               '-serial', f'file:{uart}', '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off',
               '-audiodev', f'wav,id=probe,path={wav},out.frequency=22050,out.channels=1,out.format=u8']
    if args.icount_shift is not None:
        command += ['-icount', f'shift={args.icount_shift},align=off,sleep={args.icount_sleep}']
    qmp = None
    report = {'passed': False, 'inputs_sha256': before, 'checks': {}}
    report['clock'] = {'mode': 'realtime' if args.icount_shift is None else 'icount',
                       'shift': args.icount_shift,
                       'sleep': args.icount_sleep if args.icount_shift is not None else None}
    with (out / 'qemu.log').open('wb') as errors:
        process = subprocess.Popen(command, stdout=errors, stderr=errors,
                                   creationflags=subprocess.CREATE_NO_WINDOW if sys.platform == 'win32' else 0)
    try:
        deadline = time.monotonic() + 45
        while time.monotonic() < deadline:
            if qmp is None:
                try:
                    qmp = QMP(port)
                except OSError:
                    pass
            raw = uart.read_text(errors='replace') if uart.exists() else ''
            if 'DAC_FIXTURE_PASS' in raw:
                break
            if re.search(r'Guru Meditation|abort\(\)|assert failed', raw):
                raise RuntimeError('DAC fixture panic; inspect local UART log')
            if process.poll() is not None:
                raise RuntimeError('DAC fixture QEMU exited')
            time.sleep(.05)
        else:
            raise RuntimeError('DAC fixture timeout; inspect local UART log')
        assert qmp
        if args.dac_timeline:
            qmp.execute('stop')
            # Settle model time before observing read-only diagnostic totals.
            qmp.execute('human-monitor-command', {'command-line': 'xp /1wx 0x3ff4f008'})
            report['dac_timeline'] = metrics(qmp)
        qmp.execute('quit')
        process.wait(timeout=5)
        checks = report['checks']
        checks['three_channel_lifecycles'] = re.findall(r'DAC_ROUND_PASS round=(\d+) samples=(\d+)', raw) == [
            ('0', '5040'), ('1', '10080'), ('2', '15120')]
        checks['all_writes_completed'] = 'DAC_FIXTURE_PASS samples=15120' in raw
        with wave.open(str(wav), 'rb') as recording:
            captured = recording.readframes(recording.getnframes())
            report['frames'] = recording.getnframes()
        legacy_pcm = bool(captured) and all(
            abs(value - (64 if i % 32 < 16 else 192)) <= 1 for i, value in enumerate(captured))
        report['legacy_payload_only_oracle'] = {
            'frames_equal_15120': len(captured) == 15120,
            'pcm_exact_with_quantizer_tolerance': legacy_pcm,
        }
        if args.dac_timeline:
            observed = report['dac_timeline']
            expected = bytes(64 if i % 32 < 16 else 192 for i in range(15120))
            checks['exact_15120_new_conversions'] = observed['converted-samples-total'] == len(expected)
            checks['fresh_pcm_order_sha256'] = observed['converted-pcm-sha256-total'] == hashlib.sha256(expected).hexdigest()
            checks['no_host_staging_overflow'] = observed['host-dropped-frames-total'] == 0
            checks['rendered_data_or_constant_source_code'] = bool(captured) and all(
                min(abs(value - 64), abs(value - 192)) <= 1 for value in captured)
            report['scope'] = ('Exact new-conversion count/order; constant held output is not new DMA. '
                               'Complete held-timeline lengths/phases are checked separately by CPU-free controls.')
        else:
            checks['all_samples_reached_wav'] = len(captured) == 15120
            checks['pcm_exact_with_quantizer_tolerance'] = legacy_pcm
        checks['inputs_unchanged'] = all(digest(Path(path)) == value for path, value in before.items())
        report['passed'] = all(checks.values())
    except Exception as error:
        report['error'] = str(error)
        raise
    finally:
        if process.poll() is None:
            process.terminate()
            process.wait(timeout=5)
        if qmp:
            qmp.close()
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
