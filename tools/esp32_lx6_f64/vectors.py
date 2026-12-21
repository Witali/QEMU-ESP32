# SPDX-License-Identifier: GPL-2.0-or-later
"""Finite LX6 DFP stimuli. Input order is R, S, T, F64R.lo, F64R.hi, F64S, SAR."""
import random

MASK = 0xffffffff
BASE = (0x8a2bcdef, 0x3ff12345, 0x4006789a, 0x76543210, 0x89abcdef, 0x13579bdf, 23)


def instruction(name, args):
    """Encode the exact a4/a5/a6 operands of probe.S for QEMU replay."""
    base = {'nop': 0x0020f0, 'rf64r': 0x0bce60, 'wf64r': 0x0be560,
            'f64sig': 0x0ed560, 'f64sexp': 0x1e4560, 'f64cmpl': 0xeb4560,
            'f64cmph': 0x0f4560, 'f64norm': 0x2e4560, 'f64addc': 0xfb0560,
            'f64subc': 0xfb8560, 'f64iter': 0x8e4560, 'f64rnd': 0x4e4560}[name]
    imm = [int(a) for a in args.split(',') if a.isdigit()]
    if not imm:
        return base
    if name == 'rf64r':
        return base | imm[0] << 8
    if name == 'wf64r':
        return base | imm[0] << 12
    if name in ('f64addc', 'f64subc'):
        return base | imm[0] << 13 | imm[1] << 12
    return base | imm[0] << 20 | (imm[1] << 22 if len(imm) == 2 else 0)


def forms():
    yield 'nop', '', False
    for name in ('rf64r', 'wf64r', 'f64sig', 'f64sexp', 'f64cmpl', 'f64cmph',
                 'f64norm', 'f64addc', 'f64subc', 'f64iter', 'f64rnd'):
        args = {'rf64r': 'a6', 'wf64r': 'a5,a6', 'f64sig': 'a6,a5',
                'f64addc': 'a6,a5', 'f64subc': 'a6,a5'}.get(name, 'a4,a5,a6')
        bits = {'rf64r': 1, 'wf64r': 1, 'f64cmph': 4, 'f64norm': 1,
                'f64addc': 3, 'f64subc': 3, 'f64iter': 3, 'f64rnd': 2}.get(name, 0)
        for op in range(1 << bits):
            extra = ''
            if bits == 3:
                extra = f',{op & 3},{op >> 2}'
            elif bits:
                extra = f',{op}'
            yield name, args + extra, args.startswith('a6')


def vectors(group):
    if group == 'smoke':
        return [BASE, (0,) * 7, (MASK,) * 6 + (63,)]
    if group == 'survey':
        values = vectors('smoke')
        for x in (0, 1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 63, 64, 127, 128,
                  255, 256, 0x10000, 0x80000, 0xfffff, 0x100000, 0x3ff00000,
                  0x40000000, 0x7ff00000, 0x80000000, MASK):
            values += [(x, x, x, x, x, x, x & 63),
                       (BASE[0], x, BASE[2], *BASE[3:]),
                       (BASE[0], BASE[1], x, *BASE[3:])]
        return values
    if group == 'bits':
        return [(0,) * 7] + [tuple(1 << bit if j == i else 0 for j in range(7))
                             for i in range(6) for bit in range(32)]
    if group == 'state':
        return [BASE[:5] + (1 << i, 23) for i in range(32)] + [
            tuple(v ^ (1 << bit) if j == i else v for j, v in enumerate(BASE))
            for i in range(6) for bit in range(32)]
    if group == 'edges':
        values = []
        for a, b in ((0, 0), (0, 1), (0, MASK), (MASK, 0), (MASK, 1), (MASK, MASK),
                     (1, 1), (1, 2), (2, 1), (0x80000000, 0x80000000),
                     (0x7fffffff, 1), (0x7fffffff, 0x80000001)):
            for status in (0, 1, 2, 3, 0x80000000, MASK):
                values.append((0, a, b, b, a, status, 0))
        for exponent in (0, 1, 2, 970, 1021, 1022, 1023, 1024, 1025, 1076,
                         1077, 2045, 2046, 2047):
            for sign in (0, 1 << 31):
                for frac in (0, 1, 0x80000, 0xfffff):
                    s = sign | exponent << 20 | frac
                    values.append((BASE[0], s, 0x3ff00000, 1, s, 0, 0))
        return values
    if group == 'basis':
        return sum((vectors(k) for k in ('survey', 'bits', 'state', 'edges', 'train')), [])
    if group in ('train', 'check'):
        rand = random.Random(73011 if group == 'train' else 90331)
        return [tuple(rand.getrandbits(32) for _ in range(6)) +
                (rand.getrandbits(6),) for _ in range(128)]
    raise ValueError(group)
