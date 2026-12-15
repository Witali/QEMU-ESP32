#!/usr/bin/env python3
"""CPU-free bounded-FIFO, EOF-phase and held-code DAC timeline controls.

Synthetic PCM only. New DMA conversions have their own count and SHA-256;
constant rendered holds are independently compared, never counted as new data.
The selected DAC subset uses 16-bit high-byte input, not general I2S framing.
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
from test_esp32_i2s_dac import QMP, I2S, DESC, BUFFER, DONE, EOF, TEOF, digest, enable_clock_anchor
from probe_esp32_i2s_phase import pattern

RATE = 22050
PROPERTIES = (
    'converted-samples', 'converted-samples-total', 'converted-pcm-sha256-total',
    'held-frames', 'held-frames-total', 'fetched-samples-total',
    'done-events-total', 'eof-events-total', 'teof-events-total',
    'voice-input-frames-total', 'host-dropped-frames-total',
    'fifo-samples', 'fifo-capacity', 'last-dac-code', 'last-code-valid',
)


def metrics(qmp):
    return {name: qmp.execute('qom-get', {'path': '/machine/soc/i2s0',
                                        'property': name}) for name in PROPERTIES}


def sample_ns(count):
    return (count * 1_000_000_000 + RATE - 1) // RATE


def run_case(qemu, rom, folder, samples=2046, mode=1, eof_mode=1,
             restart=False, circular=False, owner_check=False, service='observe', reset=False):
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
    now, serviced = 0, 0
    checks, events = {}, []
    pcm = pattern(samples)
    capacity = 128 if mode == 0 else 64
    descriptors = 2 if service != 'observe' else 1

    def step(target):
        nonlocal now, serviced
        while now < target:
            actual = int(vm.command(f'clock_step {min(target - now, 1_000_000)}'), 0)
            if actual <= now:
                raise RuntimeError('QTest virtual clock did not advance; check independent timer anchor')
            now = actual
            if service == 'prompt':
                status = vm.read(I2S + 0xc)
                if status & DONE:
                    serviced += 1
                    vm.write(I2S + 0x18, status)

    def observe(label):
        status = vm.read(I2S + 0xc)
        row = dict(label=label, virtual_ns=now, raw=status,
                   owner=bool(vm.read(DESC) & (1 << 31)), **metrics(qmp))
        events.append(row)
        return row

    def descriptor(address, data, following):
        packed = b''.join(bytes((0, value)) for value in data)
        vm.command(f'write {BUFFER:#x} {len(packed)} 0x{packed.hex()}')
        control = (1 << 31) | (1 << 30) | len(packed) << 12 | len(packed)
        raw = struct.pack('<III', control, BUFFER, following)
        vm.command(f'write {address:#x} 12 0x{raw.hex()}')

    try:
        vm.read(I2S + 8)
        qmp = QMP(port)
        enable_clock_anchor(vm)
        descriptor(DESC, pcm, DESC if circular else DESC + 16 if descriptors == 2 else 0)
        if descriptors == 2:
            descriptor(DESC + 16, pcm, 0)
        vm.write(I2S + 0x20, (1 << 19) | (mode << 13) | (1 << 12))
        vm.write(I2S + 0xa0, 0x89)  # TX_STOP_EN=0, no PCM bypass.
        vm.write(I2S + 0xa8, 1 << 5)  # Built-in DAC interface.
        vm.write(I2S + 0x60, (1 << 6) | (eof_mode << 8) | (int(owner_check) << 12))
        vm.write(I2S + 8, (1 << 8) | (1 << 4))
        vm.write(I2S + 0x30, (1 << 29) | (DESC & 0xfffff))
        step(1)
        initial = observe('initial-fill')
        checks['configured_fifo_capacity'] = initial['fifo-capacity'] == capacity
        checks['bounded_initial_fetch'] = initial['fetched-samples-total'] == min(capacity, samples * descriptors)
        checks['no_conversion_before_first_sample_clock'] = initial['converted-samples-total'] == 0
        if samples > capacity and not circular:
            deadline = sample_ns(samples - capacity)
            step(deadline - 1)
            before = observe('before-final-fetch')
            step(deadline)
            fetched = observe('final-fetch')
            checks['owner_held_until_bounded_fifo_accepts_buffer'] = before['owner'] and not fetched['owner']
            checks['done_at_final_fifo_push'] = not before['raw'] & DONE and bool(fetched['raw'] & DONE)
            checks['eof_respects_selected_phase'] = bool(fetched['raw'] & EOF) == (eof_mode == 0)
        if not circular and descriptors == 1:
            end = sample_ns(samples)
            step(end - 1)
            before = observe('before-last-conversion')
            step(end)
            final = observe('last-conversion')
            checks['last_conversion_on_sample_clock'] = (before['converted-samples-total'] == samples - 1 and
                                                         final['converted-samples-total'] == samples)
            checks['pop_eof_not_before_last_conversion'] = eof_mode == 0 or (not before['raw'] & EOF and bool(final['raw'] & EOF))
        step(200_000_000)
        first = observe('first-window')
        if service == 'deferred':
            serviced += bool(first['raw'] & DONE)
            vm.write(I2S + 0x18, first['raw'])
        if service != 'observe':
            checks['physical_completions_not_ack_gated'] = first['done-events-total'] == 2
            checks['latched_done_can_coalesce'] = serviced == (2 if service == 'prompt' else 1)

        frames = RATE // 5
        active_cyclic = circular and not owner_check
        expected_new = (pcm * (frames // samples + 1))[:frames] if active_cyclic else pcm * descriptors
        expected_render = expected_new if active_cyclic else expected_new + bytes((pcm[-1],)) * (frames - len(expected_new))
        if owner_check:
            checks['cyclic_owner_check_stops_reuse'] = bool(first['raw'] & (1 << 14)) and first['done-events-total'] == 1
        if restart:
            if reset:
                vm.write(0x3ff000c4, 1 << 4)
                reset_status = vm.read(I2S + 0xc)
                cleared = metrics(qmp)
                checks['reset_discards_future_fifo_and_latch'] = (
                    cleared['fifo-samples'] == cleared['last-code-valid'] ==
                    cleared['converted-samples'] == cleared['held-frames'] == reset_status == 0)
                checks['reset_keeps_past_conversion_evidence'] = (
                    cleared['converted-samples-total'] == len(expected_new) and
                    cleared['converted-pcm-sha256-total'] == hashlib.sha256(expected_new).hexdigest())
                step(now + 100_000_000)
                checks['held_reset_creates_no_future_conversions'] = metrics(qmp)['converted-samples-total'] == len(expected_new)
                vm.write(0x3ff000c4, 0)
                vm.write(I2S + 0x20, (1 << 19) | (mode << 13) | (1 << 12))
                vm.write(I2S + 0x60, (1 << 6) | (eof_mode << 8))
                vm.write(I2S + 8, (1 << 8) | (1 << 4))
            second = pattern(129, 91)
            descriptor(DESC + 32, second, 0)
            vm.write(I2S + 0x30, (1 << 29) | ((DESC + 32) & 0xfffff))
            step(now + 100_000_000)
            expected_new += second
            expected_render += second + bytes((second[-1],)) * (RATE // 10 - len(second))
            frames += RATE // 10
        final = observe('before-tx-stop')
        checks['new_conversion_count_exact'] = final['converted-samples-total'] == len(expected_new)
        checks['new_conversion_order_sha256'] = final['converted-pcm-sha256-total'] == hashlib.sha256(expected_new).hexdigest()
        checks['held_frames_separate_from_conversions'] = final['held-frames-total'] == frames - len(expected_new)
        checks['no_host_staging_loss'] = final['host-dropped-frames-total'] == 0
        checks['nonmidpoint_terminal_latch'] = final['last-code-valid'] == 1 and final['last-dac-code'] == expected_new[-1] == 165
        vm.write(I2S + 8, 0)
        step(now + 200_000_000)  # Drain host queues with TX stopped, not new holds.
        stopped = observe('stopped-drained')
        checks['tx_stop_creates_no_new_data_or_holds'] = (stopped['converted-samples-total'] == len(expected_new) and
                                                        stopped['held-frames-total'] == frames - len(expected_new))
        qmp.execute('quit')
        vm.proc.wait(timeout=5)
    finally:
        if qmp:
            qmp.close()
        vm.close()
    with wave.open(str(wav), 'rb') as recording:
        raw = recording.readframes(recording.getnframes())
        audio_format = (recording.getframerate(), recording.getnchannels(), recording.getsampwidth())
        captured_frames = recording.getnframes()
    values = struct.unpack('<' + 'h' * (len(raw) // 2), raw)
    expected = tuple((value - 128) * 256 for value in expected_render)
    checks['render_format'] = audio_format == (RATE, 2, 2)
    checks['render_length_matches_virtual_time'] = captured_frames == len(expected)
    checks['rendered_prefix_order_and_constant_held_tail'] = values[::2] == expected and values[1::2] == expected
    checks['synthetic_flash_unchanged'] = digest(flash) == flash_before
    report = dict(checks=checks, events=events, rendered_frames=captured_frames,
                  new_samples=len(expected_new), rendered_held_frames=frames - len(expected_new),
                  samples_per_descriptor=samples, fifo_mode=mode, eof_mode=eof_mode,
                  restart=restart, circular=circular, owner_check=owner_check, reset=reset,
                  service=service, serviced_done=serviced, passed=all(checks.values()))
    (folder / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + name, required=True, type=Path)
    args = parser.parse_args()
    qemu, rom, out = args.qemu.resolve(strict=True), args.rom_dir.resolve(strict=True), args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    before = digest(qemu)
    options = [(f'long-mode{mode}-eof{eof}', dict(mode=mode, eof_mode=eof))
               for mode in (0, 1) for eof in (0, 1)]
    options += [('short', dict(samples=16)), ('restart', dict(restart=True)),
                ('cyclic', dict(samples=315, circular=True)),
                ('cyclic-reset', dict(samples=315, circular=True, restart=True, reset=True)),
                ('cyclic-owner', dict(samples=315, circular=True, owner_check=True)),
                ('prompt', dict(samples=64, service='prompt')),
                ('deferred', dict(samples=64, service='deferred'))]
    results = {name: run_case(qemu, rom, out / name, **config) for name, config in options}
    report = dict(cases=results, qemu_sha256=before, qemu_unchanged=digest(qemu) == before,
                  test_sha256=digest(Path(__file__)), passed=all(r['passed'] for r in results.values()))
    (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(dict(passed=report['passed'], qemu_sha256=before,
                          checks={name: {k: v for k, v in r['checks'].items() if not v}
                                  for name, r in results.items()}), indent=2))
    return 0 if report['passed'] and report['qemu_unchanged'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
