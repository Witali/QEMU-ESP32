#!/usr/bin/env python3
"""Synthetic, CPU-free ESP32 DAC drain, native IRQ and full-reset controls.

No guest firmware, private medium, speaker output or external network is used.
WAV output is closed through localhost QMP before inspecting its actual PCM.
"""
import argparse
import hashlib
import json
from pathlib import Path
import socket
import struct
import sys
import time
import wave

sys.dont_write_bytecode = True
from test_esp32_idf6_compat import StoppedQTest, need

if not __debug__:
    raise RuntimeError('Run this verification fixture without Python -O')

I2S = 0x3ff4f000
DESC = 0x3ffb0000
BUFFER = 0x3ffb1000
DONE, EOF, TEOF = 1 << 11, 1 << 12, 1 << 16


def enable_clock_anchor(vm):
    # QTest advances only while a virtual timer is pending. Keep a masked,
    # independent TIMG alarm at one second so post-DAC-stop drain/reset checks
    # really advance time; none of these sub-second controls reaches its alarm.
    vm.write(0x3ff5f010, 1_000_000)
    vm.write(0x3ff5f014, 0)
    vm.write(0x3ff5f000, (1 << 31) | (1 << 30) | (80 << 13) | (1 << 10))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class QMP:
    def __init__(self, port):
        self.socket = socket.create_connection(('127.0.0.1', port), timeout=3)
        self.stream = self.socket.makefile('rwb')
        self.stream.readline()
        self.execute('qmp_capabilities')

    def execute(self, command, arguments=None):
        request = {'execute': command}
        if arguments is not None:
            request['arguments'] = arguments
        self.stream.write((json.dumps(request) + '\n').encode())
        self.stream.flush()
        while True:
            result = json.loads(self.stream.readline())
            need('error' not in result, 'QMP command failed')
            if 'return' in result:
                return result['return']

    def close(self):
        self.stream.close()
        self.socket.close()


def run_case(qemu, rom, folder, count=1, samples=315, circular=False,
             marked=False, reset=False, stop_restart=False, timeline=False):
    folder.mkdir(parents=True, exist_ok=False)
    flash = folder / 'synthetic-flash.bin'
    flash.write_bytes(b'\xff' * (4 * 1024 * 1024))
    before = digest(flash)
    wav = folder / 'audio.wav'
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        port = listener.getsockname()[1]
    command = [str(qemu), '-M', 'esp32,dac-rate=22050,dac-volume=50,audiodev=probe',
               '-accel', 'qtest', '-L', str(rom),
               '-drive', f'file={flash},if=mtd,format=raw,snapshot=on',
               '-nic', 'none', '-display', 'none', '-serial', 'none', '-monitor', 'none',
               '-audiodev', f'wav,id=probe,path={wav},out.frequency=22050,out.channels=1,out.format=u8',
               '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off',
               '-qtest', 'stdio', '-qtest-log', 'none']
    vm = StoppedQTest(command, folder)
    qmp = None
    result = {'descriptors': count, 'samples_each': samples,
              'circular': circular, 'eof_marked': marked, 'checks': {}}
    checks = result['checks']
    try:
        vm.read(I2S + 8)  # Wait for device realization before QMP connection.
        qmp = QMP(port)
        pcm = bytes(64 if i % 32 < 16 else 192 for i in range(samples))
        data = b''.join(bytes((0, value)) for value in pcm)
        vm.command(f'write {BUFFER:#x} {len(data)} 0x{data.hex()}')
        for i in range(count):
            following = DESC + 16 * (i + 1) if i + 1 < count else DESC if circular else 0
            control = (1 << 31) | len(data) << 12 | len(data)
            if marked:
                control |= 1 << 30
            raw = struct.pack('<III', control, BUFFER, following)
            vm.command(f'write {DESC + 16 * i:#x} 12 0x{raw.hex()}')
        vm.write(I2S + 8, 1 << 4)
        vm.write(I2S + 0x30, (1 << 29) | (DESC & 0xfffff))
        for _ in range(1000):
            vm.command('clock_step 1000000')
        raw = vm.read(I2S + 0x0c)
        result['raw_interrupts'] = raw
        checks['done_for_completed_descriptor'] = bool(raw & DONE)
        checks['eof_only_if_marked'] = bool(raw & EOF) == marked
        checks['total_eof_only_on_null_next'] = bool(raw & TEOF) != circular
        expected_eof = DESC + 16 * (count - 1) if marked else 0
        checks['eof_descriptor_address'] = vm.read(I2S + 0x38) == expected_eof
        vm.write(I2S + 0x14, DONE)
        checks['native_done_enable'] = vm.read(I2S + 0x10) == DONE
        vm.write(I2S + 0x18, DONE)
        checks['done_clear_lowers_status'] = vm.read(I2S + 0x10) == 0
        checks['dma_commands_self_clear'] = not vm.read(I2S + 0x30) & ((1 << 28) | (1 << 29))
        if stop_restart:
            vm.write(I2S + 8, 0)
            vm.write(I2S + 0x30, vm.read(I2S + 0x30) | (1 << 28))
            vm.write(I2S + 8, 1 << 4)
            for _ in range(1000):
                vm.command('clock_step 1000000')
            checks['stop_does_not_replay_on_tx_enable'] = bool(vm.read(I2S + 0x30) & (1 << 31))
        if reset:
            # Leave a real completion pending while masked, then reset.
            vm.write(I2S + 0x14, 0)
            vm.command('clock_step 20000000')
            checks['reset_precondition_pending_done'] = bool(vm.read(I2S + 0x0c) & DONE)
            qmp.execute('system_reset')
            actual = {offset: vm.read(I2S + offset) for offset in (8, 12, 20, 48, 56)}
            result['after_reset'] = actual
            checks['full_reset_clears_device'] = actual == {8: 0, 12: 0, 20: 0, 48: 1 << 31, 56: 0}
            vm.write(I2S + 0x14, DONE | TEOF)
            checks['reset_reenable_has_no_stale_irq'] = vm.read(I2S + 0x10) == 0
            vm.command('clock_step 100000000')
            checks['reset_cancels_dma_timer'] = vm.read(I2S + 0x0c) == 0
        if timeline:
            # Keep the old payload-only oracle available for pinned binaries.
            # The corrected model independently accounts for fresh conversions
            # and for the constant last-code output during a finite-chain gap.
            total_new = ((22491 if reset else 22050) if circular else samples * count)
            expected_new = (pcm * (total_new // samples + 1))[:total_new]
            observed = {name: qmp.execute('qom-get', {'path': '/machine/soc/i2s0', 'property': name})
                        for name in ('converted-samples-total', 'converted-pcm-sha256-total',
                                     'held-frames-total', 'host-dropped-frames-total')}
            result['timeline'] = observed
            checks['fresh_conversion_count'] = observed['converted-samples-total'] == total_new
            checks['fresh_conversion_order_sha256'] = observed['converted-pcm-sha256-total'] == hashlib.sha256(expected_new).hexdigest()
            checks['no_host_staging_overflow'] = observed['host-dropped-frames-total'] == 0
            vm.write(I2S + 8, 0)
            # Fixed request count also terminates if QTest has no pending timer
            # once the already-converted host queue has finished draining.
            for _ in range(200):
                vm.command('clock_step 1000000')
        qmp.execute('quit')
        vm.proc.wait(timeout=5)
    finally:
        if qmp:
            qmp.close()
        vm.close()
    checks['synthetic_flash_unchanged'] = digest(flash) == before
    with wave.open(str(wav), 'rb') as recording:
        frames = recording.getnframes()
        captured = recording.readframes(frames)
        checks['capture_format'] = (recording.getframerate(), recording.getnchannels(),
                                    recording.getsampwidth()) == (22050, 1, 1)
    expected_frames = ((22491 if reset else 22050) if circular else
                       44100 if stop_restart else 22050) if timeline else (
                           (22491 if reset else 22050) if circular else samples * count)
    checks['all_pcm_reaches_wav'] = frames == expected_frames
    expected = ((pcm * count + bytes((pcm[-1],)) * (expected_frames - samples * count))
                if timeline and not circular else (pcm * (expected_frames // samples + 1))[:expected_frames])
    checks['pcm_order_and_gain'] = bool(captured) and all(abs(a - b) <= 1 for a, b in zip(captured, expected))
    result['frames'] = frames
    result['passed'] = all(checks.values())
    (folder / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + name, required=True, type=Path)
    parser.add_argument('--dac-timeline', action='store_true')
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    qemu, rom = args.qemu.resolve(strict=True), args.rom_dir.resolve(strict=True)
    before = digest(qemu)
    cases = [('finite315', {}), ('finite4x256', {'count': 4, 'samples': 256}),
             ('marked-finite', {'marked': True}), ('circular315', {'circular': True}),
             ('stop-reenable', {'stop_restart': True}),
             ('full-reset', {'circular': True, 'reset': True})]
    results = {name: run_case(qemu, rom, out / name, timeline=args.dac_timeline, **options)
               for name, options in cases}
    report = {'passed': all(r['passed'] for r in results.values()),
              'qemu_sha256': before, 'qemu_unchanged': digest(qemu) == before,
              'test_sha256': digest(Path(__file__)), 'cases': results}
    source = Path(__file__).resolve().parent.parent
    report['source_sha256'] = {name: digest(source / name) for name in (
        'hw/audio/esp32_i2s_dac.c', 'hw/xtensa/esp32.c',
        'tools/test_esp32_idf6_compat.py')}
    report['rom_sha256'] = {name: digest(rom / name) for name in (
        'esp32-v3-rom.bin', 'esp32-v3-rom-app.bin')}
    (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))
    return 0 if report['passed'] and report['qemu_unchanged'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
