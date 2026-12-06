#!/usr/bin/env python3
"""CPU-free full-range DAC PCM conversion controls; no speaker output.

The reference uses centered unsigned PCM and an ideal scalar gain/interpolator.
Mono output retains the existing mixer sum of its two identical channels.
"""
import argparse
import hashlib
import json
from pathlib import Path
import socket
import struct
import sys
import wave

sys.dont_write_bytecode = True
from test_esp32_idf6_compat import StoppedQTest
from test_esp32_i2s_dac import QMP

I2S, DESC, BUFFER = 0x3ff4f000, 0x3ffb0000, 0x3ffb1000
PCM = bytes(value for value in range(256) for _ in range(4))


def run_case(qemu, rom, folder, volume, channels, fmt, rate):
    folder.mkdir(parents=True, exist_ok=False)
    flash, wav = folder / 'flash.bin', folder / 'audio.wav'
    flash.write_bytes(b'\xff' * (4 * 1024 * 1024))
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        port = listener.getsockname()[1]
    command = [str(qemu), '-M',
               f'esp32,dac-rate=22050,dac-volume={volume},audiodev=probe',
               '-accel', 'qtest', '-L', str(rom), '-drive',
               f'file={flash},if=mtd,format=raw,snapshot=on',
               '-nic', 'none', '-display', 'none', '-serial', 'none',
               '-monitor', 'none', '-audiodev',
               f'wav,id=probe,path={wav},out.frequency={rate},'
               f'out.channels={channels},out.format={fmt}',
               '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off',
               '-qtest', 'stdio', '-qtest-log', 'none']
    vm, qmp = StoppedQTest(command, folder), None
    try:
        vm.read(I2S + 8)
        qmp = QMP(port)
        packed = b''.join(bytes((0, value)) for value in PCM)
        vm.command(f'write {BUFFER:#x} {len(packed)} 0x{packed.hex()}')
        descriptor = struct.pack('<III', (1 << 31) |
                                 len(packed) << 12 | len(packed), BUFFER, 0)
        vm.command(f'write {DESC:#x} 12 0x{descriptor.hex()}')
        vm.write(I2S + 8, 1 << 4)
        vm.write(I2S + 0x30, (1 << 29) | (DESC & 0xfffff))
        # Stop exactly after the last conversion. The enabled DAC now renders
        # a held last code, which is checked by the separate timeline fixture.
        end = (len(PCM) * 1_000_000_000 + 22049) // 22050
        elapsed = 0
        while elapsed < end:
            amount = min(end - elapsed, 1_000_000)
            elapsed = int(vm.command(f'clock_step {amount}'), 0)
        vm.write(I2S + 8, 0)
        for _ in range(200):
            vm.command('clock_step 1000000')
        qmp.execute('quit')
        vm.proc.wait(timeout=5)
    finally:
        if qmp:
            qmp.close()
        vm.close()
    with wave.open(str(wav), 'rb') as recording:
        frames = recording.getnframes()
        raw = recording.readframes(frames)
        audio_format = (recording.getframerate(), recording.getnchannels(),
                        recording.getsampwidth())
    values = (list(raw) if fmt == 'u8' else
              list(struct.unpack('<' + 'h' * (len(raw) // 2), raw)))
    left = values[::channels]
    ratio = rate // 22050
    gain = ((volume * 255 + 50) // 100) / 255
    expected = []
    for frame in range((len(PCM) if ratio == 1 else len(PCM) - 1) * ratio):
        index, subframe = divmod(frame, ratio)
        sample = PCM[index] - 128
        if subframe:
            sample += (PCM[index + 1] - PCM[index]) * subframe / ratio
        amplitude = sample * gain * (2 if channels == 1 else 1)
        if fmt == 'u8':
            expected.append(max(0, min(255, amplitude + 128)))
        else:
            expected.append(max(-32768, min(32767, amplitude * 256)))
    errors = [abs(actual - reference)
              for actual, reference in zip(left, expected)]
    checks = {
        'format': audio_format == (rate, channels, 1 if fmt == 'u8' else 2),
        'all_frames': frames == len(expected),
        'scalar_reference_within_one_lsb': bool(errors) and max(errors) <= 1,
        'monotonic_full_range': all(a <= b for a, b in zip(left, left[1:])),
        'stereo_equal': channels == 1 or left == values[1::2],
        'synthetic_flash_unchanged': flash.read_bytes() == b'\xff' * (4 * 1024 * 1024),
    }
    return dict(volume=volume, channels=channels, format=fmt, rate=rate,
                frames=frames, max_error=max(errors), checks=checks,
                passed=all(checks.values()))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    qemu, rom, out = args.qemu.resolve(), args.rom_dir.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    before = hashlib.sha256(qemu.read_bytes()).hexdigest()
    cases = []
    for volume in (50, 100):
        for channels in (1, 2):
            for fmt in ('u8', 's16'):
                cases.append(run_case(qemu, rom, out / f'v{volume}-c{channels}-{fmt}',
                                      volume, channels, fmt, 22050))
    cases.append(run_case(qemu, rom, out / 'default-dsound-format',
                          100, 2, 's16', 44100))
    report = dict(cases=cases, qemu_sha256=before,
                  qemu_unchanged=hashlib.sha256(qemu.read_bytes()).hexdigest() == before,
                  test_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                  passed=all(case['passed'] for case in cases))
    (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))
    return 0 if report['passed'] and report['qemu_unchanged'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
