#!/usr/bin/env python3
"""CPU-free I2S0 DPORT reset contract, including CPU-only reset isolation."""
import argparse
import hashlib
import json
from pathlib import Path
import socket
import struct
import sys
import time

sys.dont_write_bytecode = True
from test_esp32_idf6_compat import StoppedQTest
from test_esp32_i2s_dac import QMP, I2S, DESC, BUFFER, DONE, TEOF

DPORT_RESET, RTC_OPTIONS = 0x3ff000c4, 0x3ff48000
I2S_RESET = 1 << 4
OFFSETS = (8, 12, 16, 20, 48, 56)
RESET_STATE = {8: 0, 12: 0, 16: 0, 20: 0, 48: 1 << 31, 56: 0}


def run(qemu, rom, out):
    out.mkdir(parents=True, exist_ok=False)
    flash = out / 'synthetic-flash.bin'
    flash.write_bytes(b'\xff' * (4 * 1024 * 1024))
    before = hashlib.sha256(flash.read_bytes()).hexdigest()
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        port = listener.getsockname()[1]
    command = [str(qemu), '-M', 'esp32,dac-rate=22050,audiodev=probe',
               '-accel', 'qtest', '-L', str(rom), '-drive',
               f'file={flash},if=mtd,format=raw,snapshot=on', '-nic', 'none',
               '-display', 'none', '-serial', 'none', '-monitor', 'none',
               '-audiodev', 'none,id=probe', '-qtest', 'stdio', '-qtest-log', 'none',
               '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off']
    vm, qmp = StoppedQTest(command, out), None
    checks, states = {}, {}

    def state():
        return {offset: vm.read(I2S + offset) for offset in OFFSETS}

    def start():
        data = b'\x00\xc0' * 315
        vm.command(f'write {BUFFER:#x} {len(data)} 0x{data.hex()}')
        raw = struct.pack('<III', (1 << 31) | len(data) << 12 | len(data), BUFFER, DESC)
        vm.command(f'write {DESC:#x} 12 0x{raw.hex()}')
        vm.write(I2S + 8, 1 << 4)
        vm.write(I2S + 0x30, (1 << 29) | (DESC & 0xfffff))
        vm.command('clock_step 20000000')

    try:
        vm.read(I2S + 8)
        qmp = QMP(port)
        start()
        states['active_masked_done'] = active = state()
        checks['real_completion_pending'] = bool(active[12] & DONE) and active[16] == 0
        checks['dma_running'] = not bool(active[48] & (1 << 31))
        # A CPU-only reset must NOT reset I2S. Let the reset request run before
        # reading back, while the synthetic DMA clock remains stopped.
        vm.write(RTC_OPTIONS, vm.read(RTC_OPTIONS) | (1 << 5))
        time.sleep(.05)
        checks['cpu_reset_preserves_peripheral'] = state() == active
        checks['cpu_software_reset_cause'] = vm.read(0x3ff48034) & 0x3f == 12
        vm.write(DPORT_RESET, 1 << 5)
        checks['unrelated_bit_readback'] = vm.read(DPORT_RESET) == 1 << 5
        checks['unrelated_bit_preserves_i2s'] = state() == active
        vm.write(DPORT_RESET, (1 << 5) | I2S_RESET)
        states['asserted'] = state()
        checks['i2s_reset_readback'] = vm.read(DPORT_RESET) == (1 << 5) | I2S_RESET
        checks['assert_clears_i2s'] = states['asserted'] == RESET_STATE
        vm.write(I2S + 8, 1 << 4)
        vm.write(I2S + 0x14, DONE | TEOF)
        vm.write(I2S + 0x30, (1 << 29) | (DESC & 0xfffff))
        vm.command('clock_step 100000000')
        checks['held_reset_blocks_restart_and_timer'] = state() == RESET_STATE
        vm.write(RTC_OPTIONS, vm.read(RTC_OPTIONS) | (1 << 5))
        time.sleep(.05)
        vm.write(I2S + 8, 1 << 4)
        checks['cpu_reset_keeps_peripheral_held'] = state() == RESET_STATE
        vm.write(DPORT_RESET, 1 << 5)
        checks['release_retains_clean_i2s'] = state() == RESET_STATE
        vm.write(I2S + 0x14, DONE | TEOF)
        checks['reenable_has_no_stale_irq'] = vm.read(I2S + 0x10) == 0
        vm.command('clock_step 100000000')
        checks['old_dma_does_not_resume'] = vm.read(I2S + 0xc) == 0
        start()
        checks['fresh_start_completes'] = bool(vm.read(I2S + 0x10) & DONE)
        vm.write(DPORT_RESET, I2S_RESET)
        checks['second_pulse_clears_fresh_dma'] = state() == RESET_STATE
        qmp.execute('system_reset')
        checks['full_reset_clears_latch'] = vm.read(DPORT_RESET) == 0
        checks['full_reset_clears_i2s'] = state() == RESET_STATE
        start()
        checks['full_reset_releases_input'] = bool(vm.read(I2S + 0xc) & DONE)
        qmp.execute('quit')
        vm.proc.wait(timeout=5)
    finally:
        if qmp:
            qmp.close()
        vm.close()
    checks['synthetic_flash_unchanged'] = hashlib.sha256(flash.read_bytes()).hexdigest() == before
    return dict(checks=checks, states=states, passed=all(checks.values()))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    qemu = args.qemu.resolve(strict=True)
    before = hashlib.sha256(qemu.read_bytes()).hexdigest()
    result = run(qemu, args.rom_dir.resolve(strict=True), args.out.resolve())
    result.update(qemu_sha256=before,
                  qemu_unchanged=hashlib.sha256(qemu.read_bytes()).hexdigest() == before,
                  test_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
    (args.out / 'report.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))
    return 0 if result['passed'] and result['qemu_unchanged'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
