#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""C3 mstatus WARL check against TRM v1.4 register 1.5 (page 35).

Reserved bits remain zero. Only MPP bit 11 is writable; bit 12 follows it.
Generate a minimal RV32 ELF directly; no SDK or physical device is used.
"""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import time


def guest():
    entry = 0x40380000
    words = [0x600000b7]  # x1 = UART0

    def li(value):
        value &= 0xffffffff
        high = (value + 0x800) & 0xfffff000
        low = (value - high) & 0xfff
        words.extend([high | 0x2b7, low << 20 | 5 << 15 | 5 << 7 | 0x13])

    def emit_word():
        for _ in range(4):
            words.extend([6 << 20 | 1 << 15 | 2 << 12 | 0x23,
                          8 << 20 | 6 << 15 | 5 << 12 | 6 << 7 | 0x13])

    for value in (0xffffffff, 0, 0x800, 0x1000):
        li(value)
        words.extend([0x30029073, 0x30002373])  # csrw mstatus,x5; csrr x6,mstatus
        emit_word()
    li(0x72657354)
    words.append(5 << 15 | 6 << 7 | 0x13)  # mv x6,x5
    emit_word()
    words.extend([0x10500073, 0xffdff06f])  # wfi; j -4
    code = struct.pack('<%dI' % len(words), *words)
    elf = struct.pack('<16sHHIIIIIHHHHHH', b'\x7fELF\1\1\1', 2, 243, 1,
                      entry, 52, 0, 0, 52, 32, 1, 0, 0, 0)
    return elf + struct.pack('<8I', 1, 84, entry, entry, len(code), len(code), 5, 4) + code


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--qemu', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    qemu = args.qemu.resolve(strict=True)
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    elf, uart = out / 'mstatus.elf', out / 'uart.bin'
    elf.write_bytes(guest())
    inputs = [qemu, Path(__file__), elf]
    pins = [digest(p) for p in inputs]
    expected = [0x201888, 0, 0x1800, 0, 0x72657354]
    report = {'passed': False, 'input_sha256': pins, 'expected': expected,
              'phases': [], 'qmp_or_hmp_quit': False}
    cmd = [str(qemu), '-M', 'esp32c3,default-peripherals=off',
           '-accel', 'tcg,thread=single', '-icount', 'shift=0,align=off,sleep=off',
           '-display', 'none', '-monitor', 'stdio', '-nic', 'none',
           '-serial', 'file:' + uart.as_posix(), '-kernel', str(elf)]
    proc = None
    with (out / 'stderr.log').open('xb') as errors:
        try:
            proc = subprocess.Popen(cmd, stdin=subprocess.PIPE,
                                    stdout=subprocess.DEVNULL, stderr=errors,
                                    creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
            deadline = time.monotonic() + 10
            for phase in (1, 2):
                while True:
                    data = uart.read_bytes() if uart.exists() else b''
                    if proc.poll() is not None:
                        raise RuntimeError('Early QEMU exit')
                    if len(data) >= 20 * phase:
                        actual = list(struct.unpack('<5I', data[(phase - 1) * 20:phase * 20]))
                        report['phases'].append(actual)
                        # Collect both reset phases, retaining any mismatch.
                        break
                    if time.monotonic() >= deadline:
                        raise TimeoutError('C3 mstatus UART deadline')
                    time.sleep(.01)
                if phase == 1:
                    proc.stdin.write(b'system_reset\n')
                    proc.stdin.flush()
            proc.communicate(b'quit\n', timeout=3)
            report['qmp_or_hmp_quit'] = proc.returncode == 0
            report['passed'] = (report['phases'] == [expected, expected] and
                                len(uart.read_bytes()) == 40 and proc.returncode == 0)
        except Exception as exc:
            report['failure'] = type(exc).__name__
        finally:
            if proc is not None and proc.poll() is None:
                proc.kill()
                proc.wait(timeout=3)
            report['exit_code'] = proc.returncode if proc is not None else None
            report['unchanged'] = pins == [digest(p) for p in inputs]
            report['passed'] &= report['unchanged']
            (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n',
                                             encoding='utf-8')
    print(json.dumps(report, indent=2))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
