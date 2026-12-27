#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Bounded dual-vCPU S3 IOMMU remapping regression, without vendor firmware.

QEMU MTTCG design: Memory maps and TLBs. Exercise cross-vCPU invalidations
through the S3 MMU adapter while both vCPUs read the mapped flash window.
This is a functional stress check, not the upstream external-firmware
reproducer or a proof of absence of every scheduling race.
"""
import argparse
import hashlib
import json
from pathlib import Path
import socket
import struct
import time

from test_esp32_cycles import Program
from test_esp32_clock_stall import need, qmp
from test_esp32_idf6_compat import StoppedQTest

DRAM = 0x3fc90000
REQUEST = DRAM + 0x100
MMU = 0x600c5000
VALUES = (0x12345678, 0xa3b4c5d6)


def rom_stub(guest_writer):
    literals = dict(a2=DRAM, a5=0x3c000000, a6=0)
    if guest_writer:
        literals.update(a9=REQUEST, a10=MMU)
    p = Program(**literals)
    # The model's fixed PRID values cdcd/abab differ at bit 13. Give each
    # core an eight-byte observation mailbox without shared writers.
    p.emit(0x03eb30)          # rsr a3, PRID
    p.emit(0x044d30)          # extui a4, a3, 13, 1 (r=4, s=shift, t=3)
    p.emit(0xb02420)          # addx8 a2, a4, a2
    start = len(p.code)
    if guest_writer:
        branch = len(p.code)
        p.emit(0)            # core 1 skips the MMIO writer
        p.emit(0x002982,     # l32i a8, a9, 0 (requested page)
               0x006a82,     # s32i a8, a10, 0 (MMU entry)
               0x0020c0)     # memw
        offset = (len(p.code) - (branch + 4)) & 0xfff
        p.code[branch:branch + 3] = (0x456 | offset << 12).to_bytes(3, 'little')
    p.emit(0x002572,          # l32i a7, a5, 0
           0x006272,          # s32i a7, a2, 0
           0x01c662,          # addi a6, a6, 1
           0x016262,          # s32i a6, a2, 4
           0x0020c0)          # memw
    p.emit(6 | (((start - (len(p.code) + 4)) & 0x3ffff) << 6))
    return p.code + bytes(0x60000 - len(p.code))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--qemu', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--mmu-writer', choices=('guest', 'qtest'), default='guest',
                        help='Guest MMIO reproduces the firmware path; qtest is a separate debug-injection diagnostic')
    parser.add_argument('--remaps', type=int, choices=(64, 1024), default=64)
    args = parser.parse_args()
    qemu = args.qemu.resolve(strict=True)
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    rom = out / 'esp32s3_rev0_rom.bin'
    need(not Path(rom.name).exists(), 'Local ROM shadow')
    rom.write_bytes(rom_stub(args.mmu_writer == 'guest'))
    flash = out / 'flash.bin'
    data = bytearray(4 * 1024 * 1024)
    for page, value in enumerate(VALUES):
        struct.pack_into('<I', data, page * 65536, value)
    flash.write_bytes(data)
    inputs = [qemu, Path(__file__), rom, flash]
    inputs += [Path(__file__).with_name(n) for n in (
        'test_esp32_cycles.py', 'test_esp32_clock_stall.py', 'test_esp32_idf6_compat.py')]
    pins = [digest(p) for p in inputs]
    report = dict(passed=False, source_contract='QEMU MTTCG: Memory maps and TLBs',
                  mmu_writer=args.mmu_writer, requested_remaps=args.remaps,
                  remaps=[], inputs_sha256=pins)
    vm = None
    quit_ok = False
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        listener.listen(1)
        listener.settimeout(4)
        command = [str(qemu), '-machine', 'esp32s3', '-smp', '2', '-S',
                   '-L', str(out), '-accel', 'tcg,thread=multi', '-nic', 'none',
                   '-display', 'none', '-serial', 'none', '-monitor', 'none',
                   '-drive', f'file={flash},if=mtd,format=raw,snapshot=on',
                   '-qtest', 'stdio', '-qtest-log', 'none',
                   '-qmp', 'tcp:127.0.0.1:' + str(listener.getsockname()[1])]
        try:
            vm = StoppedQTest(command, out)
            vm.deadline = time.monotonic() + 20
            vm.write(MMU, 0)
            conn, _ = listener.accept()
            with conn, conn.makefile('rwb') as stream:
                conn.settimeout(3)
                need('QMP' in json.loads(stream.readline(65536)), 'QMP greeting')
                qmp(stream, 'qmp_capabilities')
                cpus = qmp(stream, 'query-cpus-fast')
                need(len(cpus) == 2 and len({c['thread-id'] for c in cpus}) == 2,
                     'Expected two distinct vCPU threads')
                qmp(stream, 'cont')
                end = time.monotonic() + 15
                previous = [0, 0]
                for turn in range(args.remaps):
                    page = turn & 1
                    vm.write(REQUEST if args.mmu_writer == 'guest' else MMU, page)
                    while True:
                        rows = [[vm.read(DRAM + core * 8 + offset) for offset in (0, 4)]
                                for core in (0, 1)]
                        if all(value == VALUES[page] and count != old
                               for (value, count), old in zip(rows, previous)):
                            break
                        if time.monotonic() >= end:
                            qmp(stream, 'stop')
                            report['last_observations'] = rows
                            report['registers_at_failure'] = qmp(
                                stream, 'human-monitor-command',
                                **{'command-line': 'info registers -a'})
                            qmp(stream, 'quit')
                            quit_ok = vm.proc.wait(timeout=3) == 0
                            need(False, 'Remap observation deadline')
                        time.sleep(.001)
                    previous = [r[1] for r in rows]
                    report['remaps'].append(dict(page=page, observations=rows))
                qmp(stream, 'quit')
                quit_ok = vm.proc.wait(timeout=3) == 0
                report['distinct_vcpu_threads'] = len({c['thread-id'] for c in cpus})
                report['passed'] = quit_ok and len(report['remaps']) == args.remaps
        except Exception as exc:
            report['failure'] = type(exc).__name__
            report['reason'] = str(exc) if len(str(exc)) < 80 else 'See local logs'
        finally:
            if vm:
                vm.close(expected_exit=quit_ok)
                report.update(qmp_quit=quit_ok, exit_code=vm.proc.returncode,
                              stdout_eof=vm.eof.is_set(), controller_errors=vm.errors)
                report['passed'] &= not vm.errors and vm.eof.is_set()
            report['unchanged'] = pins == [digest(p) for p in inputs]
            report['passed'] &= report['unchanged']
            (out/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k != 'remaps'}))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
