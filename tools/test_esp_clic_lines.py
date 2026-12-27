#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check independent high CLIC enable bytes on Windows and LP64 hosts.

Oracle: official IDF v6.1.1 CLIC indexed control registers and 48-line
contract, plus ESP32-C5 TRM v1.1 register 2.66. No guest CPU is resumed.
"""
import argparse
import hashlib
import json
from pathlib import Path
import socket
import time

from test_esp32_clock_stall import need, qmp
from test_esp32_idf6_compat import StoppedQTest

BASE = 0x20801000


def exercise(vm, row):
    for high in (33, 40, 44, 47):
        low = high - 32
        addr, peer = BASE + high * 4, BASE + low * 4
        vm.write(addr, 0xa0010100)
        values = [vm.read(addr), vm.read(peer)]
        row['observations'].append(dict(high=high, low=low, high_word=values[0],
                                        untouched_low_word=values[1]))
        need(values[0] & 0xffff0100 == 0xa0010100, 'High CLIC control readback')
        need(values[1] & 0x100 == 0, 'High enable aliases a lower CLIC line')
        vm.write(addr, 0)
        vm.write(peer, 0x20000100)
        need(vm.read(addr) & 0x100 == 0, 'Lower enable aliases a high CLIC line')
        vm.write(peer, 0)
        # Byte-sized IE/ATTR writes must retain independent fields and lines.
        need(vm.command(f'writeb {addr + 1:#x} 1') == '', 'IE byte write')
        need(vm.command(f'writeb {addr + 2:#x} 1') == '', 'ATTR byte write')
        need(vm.read(addr) & 0x10100 == 0x10100, 'Independent IE/ATTR byte readback')
        need(vm.read(peer) & 0x10100 == 0, 'Byte write changed lower line')
        vm.write(addr, 0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--qemu', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    exe = args.qemu.resolve(strict=True)
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    digest = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
    inputs = [exe, Path(__file__), Path(__file__).with_name('test_esp32_clock_stall.py'),
              Path(__file__).with_name('test_esp32_idf6_compat.py')]
    pins = [digest(p) for p in inputs]
    report = dict(passed=False, input_sha256=pins, cases=[])
    for machine in ('esp32c5', 'esp32c61', 'esp32h4', 'esp32p4'):
        folder = out / machine
        folder.mkdir()
        row = dict(machine=machine, passed=False, observations=[])
        report['cases'].append(row)
        vm, quit_ok = None, False
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            listener.listen(1)
            listener.settimeout(4)
            cmd = [str(exe), '-M', machine, '-S', '-accel', 'qtest', '-display', 'none',
                   '-nic', 'none', '-serial', 'none', '-monitor', 'none',
                   '-qtest', 'stdio', '-qtest-log', 'none',
                   '-qmp', 'tcp:127.0.0.1:' + str(listener.getsockname()[1])]
            try:
                vm = StoppedQTest(cmd, folder)
                vm.deadline = time.monotonic() + 5
                vm.read(BASE)
                conn, _ = listener.accept()
                with conn, conn.makefile('rwb') as stream:
                    conn.settimeout(3)
                    need('QMP' in json.loads(stream.readline(65536)), 'QMP greeting')
                    qmp(stream, 'qmp_capabilities')
                    try:
                        exercise(vm, row)
                        row['passed'] = True
                    finally:
                        qmp(stream, 'quit')
                        quit_ok = vm.proc.wait(timeout=3) == 0
            except Exception as exc:
                row['failure'] = type(exc).__name__
                row['reason'] = str(exc) if len(str(exc)) < 80 else 'See local logs'
            finally:
                if vm:
                    vm.close(expected_exit=quit_ok)
                    row.update(qmp_quit=quit_ok, exit_code=vm.proc.returncode,
                               stdout_eof=vm.eof.is_set(), controller_errors=vm.errors)
                    row['passed'] &= quit_ok and not vm.errors and vm.eof.is_set()
    report['unchanged'] = pins == [digest(p) for p in inputs]
    report['passed'] = report['unchanged'] and all(r['passed'] for r in report['cases'])
    (out/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report, indent=2))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
