#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Differential two-core replay of a classic ESP32 DFP probe receipt."""
import argparse
import collections
import hashlib
import json
import lzma
from pathlib import Path
import struct
import sys
import zlib

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent)]
from vectors import forms, instruction, vectors
from test_esp32_cycles import (
    APP_DONE, DRAM, PRO_DONE, ROM_NAMES, Program, mailbox, need, release, run_case,
)
from test_esp32_lx6 import MODES, decoder, jump, rsr, wsr

BATCH = 40
INPUT = (DRAM + 0x100, DRAM + 0x800)
OUTPUT = (DRAM + 0x1000, DRAM + 0x11000)


def read_receipt(path):
    """Hash and validate the original JSON regardless of storage format."""
    data = path.read_bytes()
    if path.suffix == '.xz':
        data = lzma.decompress(data)
    return hashlib.sha256(data).hexdigest(), checked_rows(json.loads(data))


def checked_rows(receipt):
    ops = list(forms())
    inputs = vectors(receipt['group'])
    rows = receipt['results']
    need(receipt['forms'] == [list(op) for op in ops] and
         receipt['inputs'] == [list(v) for v in inputs], 'stimuli changed')
    need(len(rows) == len(ops) * len(inputs) and receipt['differences'] == 0,
         'incomplete or unequal hardware run')
    input_crc = zlib.crc32(b''.join(struct.pack('<7I', *v) for v in inputs))
    header = struct.pack('<5I', 0xcdcd, 0xabab, len(inputs), len(ops), input_crc)
    body = b''.join(struct.pack('<5I', *row) for row in rows)
    need(zlib.crc32(header + body + bytes(4)) == receipt['crc'], 'invalid hardware CRC')
    for i, row in enumerate(inputs):
        need(rows[i * len(ops)] == [row[0], *row[3:]], 'hardware control')
    return inputs, rows


def program(app, count, ops):
    """Run a fixed sequence over a batch. Reset all architectural inputs per op."""
    bases = decoder()
    p = Program(a2=DRAM, a3=INPUT[app], a8=OUTPUT[app], a9=count,
                a10=APP_DONE if app else PRO_DONE, a11=1, a12=0)
    p.emit(wsr(230, 12), wsr(224, 11))
    loop = len(p.code)
    for name, args, use_t in ops:
        for offset, reg in enumerate((4, 5, 6, 7, 13, 14, 15)):
            p.emit(0x2302 | reg << 4 | offset << 16)  # L32I from a3
        p.emit(bases['wur.f64r_lo'] | 0x70, bases['wur.f64r_hi'] | 0xd0,
               bases['wur.f64s'] | 0xe0, wsr(3, 15), 0x002010,
               instruction(name, args), 0x002010)
        p.emit(bases['rur.f64r_lo'] | 0x7000, bases['rur.f64r_hi'] | 0xd000,
               bases['rur.f64s'] | 0xe000, rsr(3, 15))
        for offset, reg in enumerate((6 if use_t else 4, 7, 13, 14, 15)):
            p.emit(0x6802 | reg << 4 | offset << 16)  # S32I into a8
        p.emit(0x14c882)  # ADDI a8, a8, 20
    p.emit(0x1cc332, 0xffc992, 0x002916)  # advance, decrement, BEQZ +6
    p.emit(jump(len(p.code), loop))
    p.emit(rsr(234, 7), 0x0020c0)
    p.store(7, 2 + app)
    p.store(10, app)
    p.emit(0xffff06)
    # Fail promptly on illegal instructions and expose the PC and cause.
    for i, word in enumerate((rsr(177, 7), rsr(232, 6),
                              0x006262 | (4 + app) << 16,
                              0x006272 | (2 + app) << 16,
                              0x0062a2 | app << 16, 0xffff06)):
        p.code[0x300 + i * 3:0x303 + i * 3] = word.to_bytes(3, 'little')
    return p.code


def run_batch(qemu, directory, inputs, ops, golden, offset):
    roms = [program(cpu, len(inputs), ops) for cpu in range(2)]
    clocks = []
    errors = collections.Counter()
    first = {}
    count = len(inputs) * len(ops)

    def check(vm, stream, result):
        for cpu in range(2):
            data = b''.join(struct.pack('<7I', *x) for x in inputs[::1-2*cpu])
            vm.command(f'write {INPUT[cpu]:#x} {len(data)} 0x{data.hex()}')
            vm.command(f'memset {OUTPUT[cpu]:#x} {20 * count} 0xa5')
        release(vm)
        words = mailbox(vm, stream, [PRO_DONE, APP_DONE], 6)
        need(all(0 < x < 0x40000000 for x in words[2:4]) and not any(words[4:]),
             f'unexpected trap {words}')
        clocks.append(words[2:4])
        for cpu in range(2):
            data = bytearray()
            for start in range(0, count * 20, 8192):
                size = min(count * 20 - start, 8192)
                raw = vm.command(f'read {OUTPUT[cpu] + start:#x} {size}')
                need(raw.startswith('0x') and len(raw) == 2 + 2 * size, 'short read')
                data.extend(bytes.fromhex(raw[2:]))
            for i, row in enumerate(struct.iter_unpack('<5I', data)):
                v, op = divmod(i, len(ops))
                if cpu:
                    v = len(inputs) - 1 - v
                expected = golden[v * len(ops) + op]
                if list(row) != expected:
                    key = ops[op][0]
                    errors[key] += 1
                    first.setdefault(key, dict(input=offset + v, args=ops[op][1],
                                               cpu=cpu, expected=expected, got=row))

    for mode in MODES:
        run_case(qemu, directory / f'{offset}-{mode}', 'multi' if mode == 'multi'
                 else 'single', roms, check, reference=mode == 'step')
    need(clocks[0] == clocks[1] == clocks[2], f'scheduler differences {clocks}')
    return errors, first, clocks[0]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--qemu', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--receipt', type=Path)
    p.add_argument('--only', nargs='+')
    args = p.parse_args()
    qemu = args.qemu.resolve(strict=True)
    original = hashlib.sha256(qemu.read_bytes()).hexdigest()
    need(not any(Path(n).exists() for n in ROM_NAMES), 'ROM shadow')
    out = args.out.resolve()
    out.mkdir(parents=True)
    all_ops = list(forms())
    receipt_hash = None
    if args.receipt:
        receipt_hash, (inputs, rows) = read_receipt(args.receipt)
        names = {n for n, _, _ in all_ops}
        selected = set(args.only) | {'nop'} if args.only else names
        need(selected <= names, 'unknown opcode')
        ops = [op for op in all_ops if op[0] in selected]
        golden = [x for i, x in enumerate(rows) if all_ops[i % len(all_ops)][0] in selected]
    else:
        need(not args.only, 'an opcode selection requires board results')
        inputs = vectors('survey')
        ops = all_ops[:1]
        golden = [[row[0], *row[3:]] for row in inputs]
    errors = collections.Counter()
    first, clocks = {}, []
    for start in range(0, len(inputs), BATCH):
        err, examples, ticks = run_batch(qemu, out, inputs[start:start+BATCH], ops,
                                         golden[start*len(ops):], start)
        errors.update(err)
        clocks.append(ticks)
        for key, value in examples.items():
            first.setdefault(key, value)
    need(original == hashlib.sha256(qemu.read_bytes()).hexdigest(), 'executable changed')
    report = dict(executable=original, receipt=receipt_hash, mismatches=errors,
                  first=first, cycles=clocks, modes=MODES, forms=ops,
                  observations=6 * len(inputs) * len(ops))
    (out / 'replay.json').write_text(json.dumps(report, indent=2) + '\n', encoding='ascii')
    print(report['observations'], 'core observations', dict(errors))
    need(not errors, 'hardware mismatch')


if __name__ == '__main__':
    main()
