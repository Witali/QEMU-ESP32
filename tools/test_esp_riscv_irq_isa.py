#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check C2 and C3 misa and interrupt order with generated RV32 programs."""
import argparse
import hashlib
from pathlib import Path
import struct
import subprocess
import tempfile
import time


def guest(c3):
    """Build one PT_LOAD segment at the common IRAM address. No stack or DRAM."""
    entry = 0x40380000
    mapping, enable, priority, threshold = (
        (0xc8, 0x104, 0x118, 0x194) if c3 else (0x90, 0xb8, 0xcc, 0x148))
    words = []

    def store(src, base, offset):
        words.append((offset >> 5) << 25 | src << 20 | base << 15 |
                     2 << 12 | (offset & 31) << 7 | 0x23)

    def write(base, offset, value):
        words.append(value << 20 | 0x293)  # addi x5, zero, value
        store(5, base, offset)

    def emit_word(csr):
        words.append(csr << 20 | 0x2373)  # csrr x6, csr
        for _ in range(4):
            store(6, 1, 0)
            words.append(0x00835313)  # srli x6,x6,8

    words += [0x30047073,  # csrci mstatus,8
              0x600000b7, 0x600c2137, 0x600c01b7,  # x1 UART, x2 matrix, x3 SYSTEM
              entry | 0x237, 0x10020213, 0x30521073,  # mtvec = entry + 256
              0xfff00293, 0x30429073]  # mie = -1
    emit_word(0x301)  # misa
    write(2, enable, 0)
    write(2, mapping, 5)
    write(2, mapping + 4, 6)
    write(2, priority + 4 * 4, 1)
    write(2, priority + 5 * 4, 2)
    write(2, threshold, 1)
    write(2, enable, (1 << 5) | (1 << 6))
    write(3, 0x28, 1)
    write(3, 0x2c, 1)
    words += [0x00200413, 0x30046073,  # x8 = 2, csrsi mstatus,8
              0x00041063]  # bnez x8, .
    write(1, 0, 0x55)  # marker after both mrets
    words += [0x10500073, 0xffdff06f]  # wfi, j -4
    assert len(words) <= 64
    words.extend([0] * (64 - len(words)))
    # Clear just the selected software source. The left shift drops the IRQ bit.
    words += [0x342023f3, 0xffb38393, 0x00239393, 0x003383b3]  # x7 = x3 + ((mcause-5)<<2)
    store(0, 7, 0x28)
    emit_word(0x342)  # mcause
    words += [0xfff40413, 0x30200073]  # --x8, mret
    code = struct.pack(f'<{len(words)}I', *words)
    elf = struct.pack('<16sHHIIIIIHHHHHH', b'\x7fELF\1\1\1', 2, 243, 1,
                      entry, 52, 0, 0, 52, 32, 1, 0, 0, 0)
    ph = struct.pack('<8I', 1, 84, entry, entry, len(code), len(code), 5, 4)
    return elf + ph + code


def check(args, machine, work):
    c3 = machine == 'esp32c3'
    elf = work / (machine + '.elf')
    uart = work / (machine + '.out')
    elf.write_bytes(guest(c3))
    cmd = [str(args.qemu.resolve()), '-M', machine + ',default-peripherals=off',
           '-accel', 'tcg,thread=single', '-display', 'none', '-monitor', 'stdio',
           '-serial', 'file:' + uart.as_posix(), '-nic', 'none', '-kernel', str(elf)]
    if not args.no_icount:
        cmd.extend(['-icount', 'shift=10,align=off,sleep=off'])
    if not c3:
        # esp32c2_load_firmware checks the length even when -kernel overrides resetvec.
        dummy = work / 'blank.bin'
        dummy.write_bytes(bytes(0x90000))
        cmd.extend(['-bios', str(dummy)])
    misa = 0x40101104 if c3 and args.stage == 'isa' else 0x401411ad
    order = [6, 5] if c3 and args.stage != 'baseline' else [5, 6]
    expected = struct.pack('<IIIB', misa, 0x80000000 | order[0], 0x80000000 | order[1], 0x55)
    deadline = time.monotonic() + 10
    p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.DEVNULL,
                         stderr=subprocess.DEVNULL)
    try:
        for phase in (1, 2):
            while True:
                data = uart.read_bytes() if uart.exists() else b''
                if p.poll() is not None:
                    raise RuntimeError(f'{machine} early exit {p.returncode}')
                if len(data) >= phase * len(expected):
                    if data != expected * phase:
                        raise RuntimeError(f'{machine} phase {phase} unexpected ISA, IRQ order or marker')
                    break
                if time.monotonic() >= deadline:
                    raise TimeoutError(f'{machine} phase {phase} received {len(data)} bytes')
                time.sleep(.02)
            if phase == 1:
                p.stdin.write(b'system_reset\n')
                p.stdin.flush()
        p.communicate(b'quit\n', timeout=2)
        if p.returncode or uart.read_bytes() != expected * 2:
            raise RuntimeError(f'{machine} shutdown or extra output')
    finally:
        if p.poll() is None:
            p.kill()
            p.wait(timeout=2)
    print(f'{machine} PASS twice misa={misa:#x} IRQs={order} '
          f'elf={hashlib.sha256(elf.read_bytes()).hexdigest()}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--qemu', type=Path, required=True)
    parser.add_argument('--stage', choices=('baseline', 'irq', 'isa'), default='isa')
    parser.add_argument('--no-icount', action='store_true')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        for machine in ('esp32c2', 'esp32c3'):
            check(args, machine, Path(tmp))
