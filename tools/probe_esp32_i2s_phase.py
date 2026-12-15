#!/usr/bin/env python3
"""Observe finite DMA event phases and latched-status coalescing, without CPUs.

This is a diagnostic recorder, not a hardware-acceptance oracle. It neither
invents IRQ acknowledgements nor changes the pinned executable. A WAV containing
only submitted samples cannot establish the analog value between submissions.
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
from test_esp32_i2s_dac import QMP, I2S, DESC, BUFFER, DONE, EOF, TEOF


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def pattern(count, tag=0):
    data = bytearray(32 + (((i * 73) ^ (i >> 2) ^ tag) % 192) for i in range(count))
    data[-1] = 165
    return bytes(data)


def run_case(qemu, rom, folder, samples, marked, eof_mode, service, midpoint):
    folder.mkdir(parents=True, exist_ok=False)
    flash, wav = folder / 'synthetic-flash.bin', folder / 'audio.wav'
    flash.write_bytes(b'\xff' * (4 * 1024 * 1024))
    flash_before = digest(flash)
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        port = listener.getsockname()[1]
    command = [str(qemu), '-M', 'esp32,dac-rate=22050,dac-volume=100,audiodev=probe',
               '-accel', 'qtest', '-L', str(rom), '-drive',
               f'file={flash},if=mtd,format=raw,snapshot=on', '-nic', 'none',
               '-display', 'none', '-serial', 'none', '-monitor', 'none',
               '-audiodev', f'wav,id=probe,path={wav},out.frequency=22050,out.channels=2,out.format=s16',
               '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off',
               '-qtest', 'stdio', '-qtest-log', 'none']
    vm, qmp = StoppedQTest(command, folder), None
    count = 1 if service == 'observe' else 2
    pcms = [pattern(samples, tag * 29) for tag in range(count)]
    observations, serviced, now = [], 0, 0
    try:
        vm.read(I2S + 8)
        qmp = QMP(port)
        for index, pcm in enumerate(pcms):
            data = b''.join(bytes((0, value)) for value in pcm)
            address = BUFFER + index * 0x2000
            vm.command(f'write {address:#x} {len(data)} 0x{data.hex()}')
            control = (1 << 31) | len(data) << 12 | len(data) | ((1 << 30) if marked else 0)
            following = DESC + 16 * (index + 1) if index + 1 < count else 0
            raw = struct.pack('<III', control, address, following)
            vm.command(f'write {DESC + 16 * index:#x} 12 0x{raw.hex()}')
        # Match the DAC's selected framing where the model exposes registers.
        vm.write(I2S + 0x20, (1 << 19) | (1 << 13) | (1 << 12))
        vm.write(I2S + 0xa0, 0x89)  # TX_STOP_EN=0; reset PCM bypass fields.
        vm.write(I2S + 0xa8, 1 << 5)  # Built-in ADC/DAC (LCD) interface.
        vm.write(I2S + 0x60, (1 << 6) | (int(eof_mode) << 8))
        vm.write(I2S + 0x14, DONE | EOF | TEOF)
        vm.write(I2S + 8, (1 << 8) | (1 << 4))
        vm.write(I2S + 0x30, (1 << 29) | (DESC & 0xfffff))
        previous = None
        # Fine initial observations, then <=1ms steps through the drain/gap.
        times = [0, 1, 10, 1000, 100000] + list(range(1000000, 200000001, 1000000))
        for target in times:
            if target != now:
                now = int(vm.command(f'clock_step {target - now}'), 0)
            raw = vm.read(I2S + 0xc)
            owners = [bool(vm.read(DESC + 16 * i) & (1 << 31)) for i in range(count)]
            state = dict(raw=raw, owners=owners, park=bool(vm.read(I2S + 0x30) & (1 << 31)),
                         eof_descriptor=vm.read(I2S + 0x38),
                         flags=[name for bit, name in ((DONE, 'DONE'), (EOF, 'EOF'),
                                                      (TEOF, 'TEOF'), (1 << 5, 'TX_REMPTY')) if raw & bit])
            if state != previous:
                observations.append(dict(virtual_ns=now, **state))
                previous = state
            if service == 'prompt' and raw & (DONE | TEOF):
                serviced += bool(raw & DONE)
                vm.write(I2S + 0x18, raw)
        if service == 'deferred':
            raw = vm.read(I2S + 0xc)
            serviced += bool(raw & DONE)
            vm.write(I2S + 0x18, raw)
        qmp.execute('quit')
        vm.proc.wait(timeout=5)
    finally:
        if qmp:
            qmp.close()
        vm.close()
    with wave.open(str(wav), 'rb') as recording:
        frames = recording.getnframes()
        captured = recording.readframes(frames)
        audio_format = (recording.getframerate(), recording.getnchannels(), recording.getsampwidth())
    values = struct.unpack('<' + 'h' * (len(captured) // 2), captured)
    left, right = values[::2], values[1::2]
    expected = tuple((value - midpoint) * 256 for pcm in pcms for value in pcm)
    output = dict(format=audio_format, frames=frames, submitted_samples=len(expected),
                  exact_submitted_pcm=left == expected and right == expected,
                  terminal_s16=left[-1] if left else None, terminal_input_code=165,
                  virtual_observation_ns=now, wav_duration_ns=frames * 1000000000 // 22050,
                  analog_gap_value_observed=False)
    result = dict(samples_per_descriptor=samples, descriptors=count, marked_eof=marked,
                  eof_mode=eof_mode, service=service, events=observations, output=output,
                  flash_unchanged=digest(flash) == flash_before)
    if count == 2:
        index = serviced % count
        result['driver_inference'] = dict(done_callbacks_if_handled_as_frozen_driver=serviced,
                                         resulting_cur_index=index,
                                         would_restart_after_teof=((index - 1) % count != count - 1),
                                         actual_driver_executed=False)
    (folder / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--u8-midpoint', type=int, choices=(127, 128), default=128,
                        help='Known pinned converter convention; not a hardware setting')
    args = parser.parse_args()
    qemu, rom, out = args.qemu.resolve(strict=True), args.rom_dir.resolve(strict=True), args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    before = digest(qemu)
    results = []
    for samples in (16, 128, 512, 2046):
        for marked in (False, True):
            for eof_mode in (False, True):
                results.append(run_case(qemu, rom, out / f'n{samples}-e{int(marked)}-m{int(eof_mode)}',
                                        samples, marked, eof_mode, 'observe', args.u8_midpoint))
    for service in ('prompt', 'deferred'):
        results.append(run_case(qemu, rom, out / service, 64, False, True, service, args.u8_midpoint))
    report = dict(scope='Diagnostic event recorder; not hardware acceptance', cases=results,
                  qemu_sha256=before, qemu_unchanged=digest(qemu) == before,
                  test_sha256=digest(Path(__file__)),
                  exact_submitted_pcm_all=all(r['output']['exact_submitted_pcm'] for r in results),
                  controller_completed=True)
    (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(dict(output=str(out),cases=len(results),qemu_sha256=before,
                          qemu_unchanged=report['qemu_unchanged'],
                          exact_submitted_pcm_all=report['exact_submitted_pcm_all'],
                          controller_completed=True),indent=2))
    return 0 if (report['qemu_unchanged'] and report['exact_submitted_pcm_all']
                 and all(r['flash_unchanged'] for r in results)) else 1


if __name__ == '__main__':
    raise SystemExit(main())
