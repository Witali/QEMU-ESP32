#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Cross-check the classic ESP32 decoder table in three cycle schedulers.

Each VM starts both LX6 cores in separate synthetic ROMs, executes one
selected opcode on each, then exchanges results via shared DRAM. A fresh
VM per opcode isolates privileged state, memory and exception vectors.
"""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from esp32_lx6_f64.vectors import BASE as DFP_BASE, forms, instruction
from test_esp32_cycles import (
    APP_DONE, DRAM, PRO_DONE, ROM_NAMES, TIMER0, need, qmp, release, run_machine,
)


TABLE = (Path(__file__).resolve().parents[1] /
         'target/xtensa/core-esp32/xtensa-modules.inc.c')
BASE = 0x40000000
SITE = 0x500
END = 0x600
MASK = 0xffffffff
MODES = ('step', 'single', 'multi')


def decoder():
    source = TABLE.read_text(encoding='utf-8')
    body = source.split('opcodes[] = {', 1)[1].split('};', 1)[0]
    entries = re.findall(r'\{ "([^"]+)", ICLASS_', body)
    bases = dict(re.findall(
        r'Opcode_(\w+)_Slot_\w+_encode \(xtensa_insnbuf slotbuf\)\s+'
        r'\{\s+slotbuf\[0\] = (0x[0-9a-f]+|0);', source))
    count = int(re.search(r'(\d+), opcodes, 0,', source)[1])
    need(count == len(entries) == len(set(entries)) == 513, 'LX6 table changed')
    return {n: int(bases[n.replace('.', '_')], 0) for n in entries}


def packed(name, code):
    return code.to_bytes(2 if name.endswith('.n') else 3, 'little')


def verify_codes(objdump, listing, out, ops):
    """Independently decode every stimulus, including the expected traps."""
    buf = bytearray()
    expected = {}
    for name, code in ops.items():
        data = packed(name, code)
        expected[len(buf)] = (name, data.hex())
        buf.extend(data)
    path = out / 'stimuli.bin'
    path.write_bytes(buf)
    if listing:
        text = listing.read_text(encoding='utf-8')
    else:
        text = subprocess.check_output(
            [objdump.resolve(strict=True), '-D', '-z', '-b', 'binary', '-m', 'xtensa', path],
            timeout=30, text=True)
    decoded = {int(at, 16): (name, raw) for at, raw, name in re.findall(
        r'^\s*([0-9a-f]+):\s+([0-9a-f]+)\s+(\S+)', text, re.M)}
    for at, value in expected.items():
        need(decoded.get(at) == value, f'{at:x} {value} vs {decoded.get(at)}')
    need(len(decoded) == len(expected), 'extra decoded instructions')
    (out / 'disassembly.txt').write_text(text, encoding='utf-8')


def encoding(n, base):
    """Choose a legal operand tuple. Most formats use r=3, s=4, t=5."""
    if n in DFP:
        return instruction(n, DFP[n][0])
    stem = n.split('.')[0]
    if stem in ('rsr', 'wsr', 'xsr', 'wur'):
        return base | 0x30
    if stem == 'rur':
        return base | 0x3000
    if n != 'mul.s' and stem in ('mul', 'muls', 'mula', 'umul', 'lddec', 'ldinc'):
        load = n.endswith(('lddec', 'ldinc'))
        return base | (0x600 if load else 0x400 if '.a' in n else 0) | (
            0x50 if '.aa.' in n or '.da.' in n else 0)
    if n in ('lsi', 'lsip', 'ssi', 'ssip'):
        return base | 0x10630
    if n in ('lsx', 'lsxp', 'ssx', 'ssxp'):
        return base | 0x3650
    if n in ('l8ui', 'l16si', 'l16ui', 'l32i', 'l32i.n', 's8i', 's16i',
             's32i', 's32i.n', 's32ri', 'l32ai', 's32c1i'):
        return base | 0x630
    if n in ('l32e', 's32e', 's32nb'):
        return base | 0xf630
    if n in ('beqz.n', 'bnez.n', 'beqz', 'bnez', 'bltz', 'bgez'):
        return base | 0x8400
    if n.startswith('b') and not n.startswith('break'):
        return base | (0x80300 if n in ('bf', 'bt') else
                       0x81400 if n.endswith('i') else 0x80450)
    if n.startswith('callx') or n == 'jx':
        return base | 0x600
    if n.startswith('call'):
        return base | 2 << 6
    if n.startswith('loop'):
        return base | 0x20400
    if n in ('any4', 'all4', 'any8', 'all8'):
        return base | 0x430
    if n in ('ssr', 'ssl', 'ssa8l', 'ssa8b', 'idtlb', 'iitlb'):
        return base | 0x400
    if n in ('pdtlb', 'pitlb', 'rdtlb0', 'rdtlb1', 'ritlb0', 'ritlb1',
             'witlb', 'wdtlb', 'rer', 'wer', 'nsa', 'nsau', 'movsp'):
        return base | 0x430
    if n in ('round.s', 'ceil.s', 'floor.s', 'trunc.s', 'utrunc.s',
             'float.s', 'ufloat.s', 'wfr', 'rfr', 'mov.s', 'abs.s', 'neg.s',
             'sqrt0.s', 'div0.s', 'recip0.s', 'rsqrt0.s', 'nexp01.s',
             'addexp.s', 'addexpm.s', 'mkdadj.s', 'mksadj.s'):
        return base | 0x3400
    if n in ('add.s', 'sub.s', 'mul.s', 'madd.s', 'msub.s', 'maddn.s',
             'divn.s', 'moveqz.s', 'movnez.s', 'movltz.s', 'movgez.s',
             'movf.s', 'movt.s', 'un.s', 'ult.s', 'ule.s', 'ueq.s', 'olt.s',
             'ole.s', 'oeq.s', 'andb', 'andbc', 'orb', 'orbc', 'xorb',
             'add.n', 'add', 'sub', 'addx2', 'addx4', 'addx8', 'subx2',
             'subx4', 'subx8', 'and', 'or', 'xor', 'moveqz', 'movnez',
             'movltz', 'movgez', 'movt', 'movf', 'min', 'max', 'minu',
             'maxu', 'mul16u', 'mul16s', 'mull', 'muluh', 'mulsh', 'quou',
             'quos', 'remu', 'rems', 'src'):
        return base | 0x3450
    return base | {
        'const.s': 0x3100, 'j': 8 << 6, 'rfi': 0x200,
        'entry': 0x4100, 'rotw': 0x10,
        'l32r': 0xff0030, 'movi': 0x50030, 'movi.n': 0x5300,
        'addi.n': 0x3450, 'mov.n': 0x430, 'addi': 0x50430, 'addmi': 0x50430,
        'extui': 0x303340, 'abs': 0x3040, 'neg': 0x3040,
        'sll': 0x3400, 'srl': 0x3040, 'sra': 0x3040, 'ssai': 0x300,
        'slli': 0x1034d0, 'srli': 0x3340, 'srai': 0x3340, 'rsil': 0x230,
        'clamps': 0x3400, 'sext': 0x3400, 'read_impwire': 0x30,
        'setb_expstate': 0x30, 'clrb_expstate': 0x30, 'wrmsk_expstate': 0x430,
    }.get(n, 0)


# These names are present in the generated ISA but absent from the
# classic core's translator lists, or explicitly rejected by the translator.
DFP = {}
for mnemonic, operands, dest_t in forms():
    if mnemonic != 'nop':
        DFP.setdefault(mnemonic, (operands, dest_t))
OCD_ONLY = {'lddr32.p', 'sddr32.p', 'rfdo', 'rfdd'}
REJECTED = {'ill', 'ill.n', 'wsr.configid0', 'wsr.debugcause', 'xsr.debugcause'}
DISABLED = {'rsr.litbase', 'wsr.litbase', 'xsr.litbase', 'wsr.mmid'}


def rsr(index, reg):
    return 0x030000 | index << 8 | reg << 4


def wsr(index, reg):
    return 0x130000 | index << 8 | reg << 4


def move(dst, src):
    return 0x200000 | dst << 12 | src << 8 | src << 4


def jump(at, dest):
    return 6 | ((dest - at - 4) & 0x3ffff) << 6


def fp(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


class Fixture:
    def __init__(self, name, bases, app):
        self.name = name
        self.bases = bases
        self.app = app
        self.code = bytearray(0x400)
        self.slot = 0x104
        self.scratch = DRAM + 0x400 + app * 0x8000
        self.seed = 0x7654cdef + app
        self.initial = 0x10203040 + app
        self.kind = 'value'
        self.expected = {3: self.initial, 9: 0}
        self.after = []
        self.transfer = False
        self.save_link = False
        self.wanted_mem = self.seed
        self.address = self.scratch
        self.inputs = []

    def emit(self, *words):
        for word in words:
            self.code.extend(word.to_bytes(3, 'little'))

    def literal(self, reg, value):
        need(self.slot < 0x280, 'literal pool exhausted')
        struct.pack_into('<I', self.code, self.slot, value & MASK)
        rel = (self.slot - ((len(self.code) + 3) & ~3)) // 4
        self.emit(1 | reg << 4 | (rel & 0xffff) << 8)
        self.slot += 4

    def set_sr(self, index, value):
        self.literal(15, value)
        self.emit(wsr(index, 15))

    def pad(self, to):
        size = to - len(self.code)
        need(size >= 0 and size != 1, 'bad ROM alignment')
        while (to - len(self.code)) % 3:
            self.code.extend(b'\x3d\xf0')
        self.emit(*([0x0020f0] * ((to - len(self.code)) // 3)))

    def vector(self, at, debug):
        # Capture the address of the trapping opcode as well as the cause.
        ops = (rsr(234, 8), rsr(182 if debug else 177, 3),
               rsr(233 if debug else 232, 9), 0x01a0d2, jump(at + 12, END))
        for i, op in enumerate(ops):
            self.code[at + i * 3:at + i * 3 + 3] = op.to_bytes(3, 'little')

    def build(self, code, prepare=None):
        self.vector(0x300, False)
        self.vector(0x280, True)
        struct.pack_into('<I', self.code, 0x100, self.seed)
        self.set_sr(230, 0)  # kernel, exceptions enabled
        self.set_sr(224, 1)  # CPENABLE
        self.set_sr(99, 0x15)  # ATOMCTL, bypass memory
        self.literal(3, self.initial)
        self.literal(4, 0x80030005)
        self.literal(5, 0x70050003)
        self.literal(6, self.scratch)
        self.literal(9, 0)
        self.literal(13, 0)
        (prepare or configure)(self)
        self.pad(SITE - 3)
        self.emit(rsr(234, 7))
        self.code.extend(packed(self.name, code))
        if self.transfer:
            # Taken paths arrive at SITE + 12. A wrong path cannot reach
            # the same output through the fall-through marker.
            self.emit(0x01c332)
            self.emit(jump(len(self.code), SITE + 15))
            self.pad(SITE + 12)
            self.emit(0x02c332)
        elif self.name.startswith('loop'):
            self.emit(0x01c332)
        if self.save_link:
            self.emit(move(9, 8))
        self.emit(rsr(234, 8), *self.after)
        self.emit(jump(len(self.code), END))
        self.code.extend(bytes(END - len(self.code)))
        self.exchange()
        return bytes(self.code)

    def exchange(self):
        # Shared payload and release flags occupy distinct words of one
        # bank. Acquire the peer flag before consuming its payload.
        self.literal(2, DRAM)
        self.literal(10, APP_DONE if self.app else PRO_DONE)
        out = 2 + 10 * self.app
        peer = 2 + 10 * (1 - self.app)
        for i, reg in enumerate((3, 9, 7, 8, 13, 6)):
            self.emit(0x6202 | reg << 4 | (out + i) << 16)
        self.emit(0x0020c0, 0x00f2a2 | (out + 6) << 16)  # MEMW, S32RI
        self.emit(0x00b2b2 | (peer + 6) << 16, 0xff9b16)  # L32AI, BEQZ -7
        self.emit(0x0022c2 | peer << 16)
        self.emit(0x0062b2 | (out + 7) << 16, 0x0062c2 | (out + 8) << 16)
        self.emit(rsr(234, 14), 0x0062e2 | (out + 9) << 16)
        self.emit(0x0062a2 | self.app << 16, 0xffff06)


def special(p):
    n = p.name
    op, key = n.split('.')
    if op in ('rur', 'wur'):
        value = {'fcr': 2, 'fsr': 0x380}.get(key, 0x12ab)
        if key.startswith('f64'):
            value = 0xf1234567 ^ (p.app << 27) ^ p.bases['wur.' + key]
        if op == 'rur':
            p.literal(15, value)
            p.emit(p.bases['wur.' + key] | 0xf0)
        else:
            p.literal(3, value)
            p.after.append(p.bases['rur.' + key] | 0x9000)
            p.expected[9] = value
        p.expected[3] = value
        return

    index = (p.bases[n] >> 8) & 255
    if key == 'ccount':
        p.kind = 'counter'
        p.expected.pop(3)
        if op != 'rsr':
            p.literal(3, 12345)
        return
    if key in ('intset', 'intclear'):
        if key == 'intclear':
            p.set_sr(226, 128)
        p.literal(3, 128)
        p.after.append(rsr(226, 9))
        p.expected = {3: 128, 9: 128 if key == 'intset' else 0}
        return
    if key == 'windowbase' and op != 'rsr':
        p.literal(3, 1)
        # A rotation by one maps the old a7 onto the new a3.
        # Map a8 and a9 back to a12 and a13 when restoring the old window.
        p.after.extend([rsr(72, 9), 0x4080f0, move(8, 12), move(9, 13), 0x00a0d2])
        p.expected = {3: 0 if op == 'xsr' else 1, 9: 1}
        return
    old = {'configid0': 0xc2bcfffe, 'configid1': 0x1cc5fe96, 'memctl': 1,
           'prid': 0xabab if p.app else 0xcdcd, 'vecbase': BASE,
           'cpenable': 1, 'atomctl': 0x15}.get(key, 0)
    value = {'sar': 19, 'memctl': 0,
             'ps': 2, 'vecbase': BASE + 0x1000, 'icountlevel': 1,
             'ibreakenable': 1, 'atomctl': 0x2a, 'cpenable': 0,
             'acchi': 0x47, 'intenable': 0x80, 'br': 0xabcd,
             'windowstart': 3}.get(key, 0x1256)
    if key.startswith('ccompare'):
        value = 0x12345678
    if op == 'rsr':
        if 'wsr.' + key in p.bases and 'wsr.' + key not in REJECTED and key != 'windowbase':
            p.set_sr(index, value)
            old = value
        p.expected[3] = old
    else:
        p.literal(3, value)
        p.after.append(rsr(index, 9))
        p.expected = {3: old if op == 'xsr' else value, 9: value}


def mac(p):
    parts = p.name.split('.')
    p.literal(4, 0x00030005)
    p.literal(5, 0x0007000b)
    p.set_sr(32, 0x000d0011)
    p.set_sr(34, 0x00130017)
    p.set_sr(16, 1)
    acc = 1
    if len(parts) > 1:
        x = (5, 3) if parts[1][0] == 'a' else (17, 13)
        y = (11, 7) if parts[1][1] == 'a' else (23, 19)
        prod = x[parts[2][0] == 'h'] * y[parts[2][1] == 'h']
        acc = {'mul': prod, 'umul': prod, 'mula': 1 + prod, 'muls': 1 - prod}[parts[0]]
    p.after.extend([rsr(16, 3), rsr(17, 9)])
    p.expected = {3: acc & MASK, 9: MASK if acc < 0 else 0}
    if parts[-1] in ('ldinc', 'lddec'):
        p.address += 4 if parts[-1] == 'ldinc' else -4
        p.after.append(rsr(32, 13))
        p.expected.update({6: p.address, 13: p.seed})


def floating(p):
    n = p.name
    for reg, val in ((3, 2), (4, 2.25), (5, 4)):
        p.literal(15, fp(val))
        p.emit(0xfa0f50 | reg << 12)
    p.literal(4, 7)
    p.literal(5, 4)
    p.set_sr(4, 32)
    if n.startswith(('ls', 'ss')):
        # Post-increment forms transfer at the original base.
        if not n.endswith('p'):
            p.address += 4
        if n.startswith('ss'):
            p.wanted_mem = fp(2)
            expected = fp(2)
        else:
            expected = p.seed
        p.expected[6] = p.scratch + (4 if n.endswith('p') else 0)
    elif n in ('un.s', 'ult.s', 'ule.s', 'ueq.s', 'olt.s', 'ole.s', 'oeq.s'):
        p.after.append(rsr(4, 3))
        p.expected[3] = 32 + 8 * (n in ('ult.s', 'ule.s', 'olt.s', 'ole.s'))
        return
    elif n in ('rfr', 'round.s', 'ceil.s', 'floor.s', 'trunc.s', 'utrunc.s'):
        p.expected[3] = {'rfr': fp(2.25), 'ceil.s': 3}.get(n, 2)
        return
    else:
        # The table seeds and adjustment bit layout are model-specific.
        # The extension suite checks the final numerical results separately.
        model = {'div0.s': 0x3ee38000, 'recip0.s': 0x3ee38000,
                 'sqrt0.s': 0x3f2ac000, 'rsqrt0.s': 0x3f2ac000,
                 'mkdadj.s': 0x3f9fc000, 'mksadj.s': 0x3f9fc000}
        values = {'abs.s': 2.25, 'neg.s': -2.25, 'mov.s': 2.25,
                  'moveqz.s': 2, 'movnez.s': 2.25, 'movltz.s': 2,
                  'movgez.s': 2.25, 'movf.s': 2, 'movt.s': 2.25,
                  'float.s': 7, 'ufloat.s': 7, 'add.s': 6.25, 'sub.s': -1.75,
                  'mul.s': 9, 'madd.s': 11, 'msub.s': -7, 'const.s': 1,
                  'maddn.s': 11, 'divn.s': 11, 'nexp01.s': -2.25,
                  'addexp.s': 4, 'addexpm.s': 2 ** -62}
        if n in model:
            p.kind = 'model'
            expected = model[n]
        else:
            expected = 7 if n == 'wfr' else fp(values[n])
    p.after.append(0xfa3340)  # RFR a3, f3
    p.expected[3] = expected


BRANCHES = {
    'beqz.n': 0, 'bnez.n': 1, 'beqz': 0, 'bnez': 1, 'bgez': 0, 'bltz': -1,
    'beqi': 1, 'bnei': 2, 'bgei': 1, 'blti': 0, 'bbci': 0, 'bbsi': 65536,
    'bgeui': 65536, 'bltui': 1, 'beq': 3, 'bne': 1, 'bge': 3, 'blt': -1,
    'bgeu': -1, 'bltu': 2, 'bany': 2, 'bnone': 4, 'ball': 7, 'bnall': 4,
    'bbc': 0, 'bbs': 8, 'bf': 0, 'bt': 8,
}


def transfer(p):
    n = p.name
    target = BASE + SITE + 12
    p.transfer = True
    p.expected[3] += 2
    if n in BRANCHES:
        # One taken and one fall-through on the same edge of the two CPUs.
        x = BRANCHES[n]
        if p.app:
            x = {'beqz': 1, 'beqz.n': 1, 'bnez': 0, 'bnez.n': 0,
                 'bgez': -1, 'bltz': 1, 'beqi': 2, 'bnei': 1, 'bgei': 0,
                 'blti': 1, 'bbci': 65536, 'bbsi': 0, 'bgeui': 1, 'bltui': 65536,
                 'beq': 0, 'bne': 3, 'bge': 1, 'blt': 4, 'bgeu': 1, 'bltu': -1,
                 'bany': 0, 'bnone': 1, 'ball': 1, 'bnall': 7, 'bbc': 8,
                 'bbs': 0, 'bf': 8, 'bt': 0}[n]
            p.expected[3] -= 1
        p.literal(4, x)
        p.literal(5, 3)
        if n in ('bf', 'bt'):
            p.set_sr(4, x)
    elif n.startswith('call'):
        reg = int(n.removeprefix('call').lstrip('x'))
        p.literal(6, target)
        p.after.append(move(9, reg))
        p.expected[9] = ((reg // 4) << 30 if reg else BASE) | (SITE + 3)
        if reg == 8:
            # Preserve the link before the ending CCOUNT sample.
            p.save_link = True
            p.after.clear()
    elif n in ('retw', 'retw.n'):
        p.set_sr(73, 0x8001)
        p.set_sr(230, 0x40000)
        p.literal(0, target)
        p.after.extend([move(7, 11), rsr(72, 3), rsr(73, 9), 0x00a0d2])
        p.expected = {3: 15, 9: 0x8000}
    elif n.startswith('rf'):
        p.set_sr(177, target)
        p.set_sr(192, target)
        p.set_sr(178, target)
        p.set_sr(194, 0)
        p.set_sr(230, 16)
        if n in ('rfwo', 'rfwu'):
            p.set_sr(73, int(n == 'rfwo'))
            p.after.append(rsr(73, 9))
            p.expected[9] = int(n == 'rfwu')
    elif n in ('ret', 'ret.n', 'jx'):
        p.literal(0 if n != 'jx' else 6, target)


def memory(p):
    n = p.name
    if n in ('l32e', 's32e'):
        p.address -= 4
    if n == 's32nb':
        p.address += 60
    if n.startswith('l'):
        p.expected[3] = {'l8ui': p.seed & 255, 'l16ui': p.seed & 65535,
                         'l16si': p.seed | 0xffff0000}.get(n, p.seed)
    else:
        mask = {'s8i': 255, 's16i': 65535}.get(n, MASK)
        p.wanted_mem = (p.seed & ~mask) | (p.initial & mask)
        if n == 's32c1i':
            p.set_sr(12, p.seed)
            p.expected[3] = p.seed


def arithmetic(p):
    n = p.name
    x, y = 0x80030005, 0x70050003
    signed = x - (1 << 32)
    p.set_sr(3, 3)
    p.set_sr(4, 32)
    values = {
        'add': x + y, 'add.n': x + y, 'addi': x + 5, 'addi.n': x + 5,
        'addmi': x + 1280, 'addx2': x * 2 + y, 'addx4': x * 4 + y,
        'addx8': x * 8 + y, 'sub': x - y, 'subx2': x * 2 - y,
        'subx4': x * 4 - y, 'subx8': x * 8 - y, 'abs': -signed, 'neg': -x,
        'max': y, 'min': x, 'maxu': x, 'minu': y, 'sext': 5, 'clamps': -128,
        'mov.n': x, 'movi': 5, 'movi.n': 5, 'moveqz': p.initial, 'movnez': x,
        'movltz': p.initial, 'movgez': x, 'movf': p.initial, 'movt': x,
        'and': x & y, 'or': x | y, 'xor': x ^ y, 'extui': (x >> 3) & 15,
        'sll': x << 29, 'srl': x >> 3, 'sra': signed >> 3,
        'slli': x << 3, 'srli': x >> 3, 'srai': signed >> 3,
        'src': ((x << 32) | y) >> 3, 'nsa': 0, 'nsau': 0,
        'mul16u': 15, 'mul16s': 15, 'mull': x * y,
        'muluh': x * y >> 32, 'mulsh': signed * y >> 32,
        'quou': x // y, 'quos': -1, 'remu': x % y, 'rems': signed + y,
    }
    need(n in values, 'no fixture for ' + n)
    p.expected[3] = values[n] & MASK


def dfp(p):
    """First smoke vector, selector zero. Full state/selector replay is separate."""
    r, s, t, lo, hi, flags, sar = DFP_BASE
    golden = {
        'rf64r':    (lo, flags, lo, hi),
        'wf64r':    (r, flags, t, s),
        'f64sig':   (0x00112345, flags, lo, hi),
        'f64sexp':  (0x89a12345, flags, lo, hi),
        'f64cmpl':  (0x14, 0x14, lo, hi),
        'f64cmph':  (0x00120c00, 0x00120c00, 0, 0),
        'f64norm':  (0x13138bdf, 0x13138bdf, lo, hi),
        'f64addc':  (0x7ff79be0, 0x13539bdf, lo, hi),
        'f64subc':  (0x00155555, flags, lo, hi),
        'f64iter':  (0x5357fbdf, 0x89abcdef, 0xa2f86620, 0xd3667899),
        'f64rnd':   (0xfff00000, flags, 0, 0xfff00000),
    }
    for reg, value in enumerate((r, s, t), 4):
        p.literal(reg, value)
    for name, value in (('f64r_lo', lo), ('f64r_hi', hi), ('f64s', flags)):
        p.literal(15, value)
        p.emit(p.bases['wur.' + name] | 0xf0)
    p.set_sr(3, sar)
    p.after.extend([move(3, 6 if DFP[p.name][1] else 4),
                    p.bases['rur.f64s'] | 0x9000,
                    p.bases['rur.f64r_lo'] | 0x6000,
                    p.bases['rur.f64r_hi'] | 0xd000])
    p.expected = dict(zip((3, 9, 6, 13), golden[p.name]))
    p.kind = 'hardware'


def configure(p):
    n = p.name
    stem = n.split('.')[0]
    if n in DFP:
        dfp(p)
    elif n in REJECTED | DISABLED | OCD_ONLY | {'syscall', 'break', 'break.n'}:
        p.kind = ('ocd-only' if n in OCD_ONLY else
                  'disabled' if n in DISABLED else 'exception')
        cause = {'syscall': 1, 'break': 8, 'break.n': 16}.get(n, 0)
        p.expected = {3: BASE + SITE, 9: cause, 13: 1}
    elif n == 'waiti':
        p.set_sr(228, TIMER0)
        p.set_sr(240, 512)
        p.expected = {3: BASE + SITE + 3, 9: 4, 8: 512, 13: 1}
    elif stem in ('rsr', 'wsr', 'xsr', 'rur', 'wur'):
        special(p)
    elif n.endswith('.s') or n in ('wfr', 'rfr', 'lsi', 'lsip', 'lsx', 'lsxp',
                                   'ssi', 'ssip', 'ssx', 'ssxp'):
        floating(p)
    elif stem in ('mul', 'muls', 'mula', 'umul', 'lddec', 'ldinc'):
        mac(p)
    elif n in BRANCHES or n.startswith(('call', 'ret', 'rf')) or n in ('j', 'jx'):
        transfer(p)
    elif n.startswith(('l8', 'l16', 'l32', 's8', 's16', 's32')):
        memory(p)
    elif n.startswith('loop'):
        p.literal(4, 3)
        p.expected[3] += 3
    elif n in ('entry', 'rotw'):
        if n == 'entry':
            p.set_sr(73, 1)
            p.set_sr(230, 0x50000)
            p.literal(1, p.scratch)
        p.after.extend([move(7, 3), rsr(72, 3), move(9, 1), 0x00a0d2])
        p.expected = {3: 1, 9: p.scratch - 32 if n == 'entry' else 0x70050003}
    elif n == 'movsp':
        p.set_sr(73, 0x8001)
        p.expected[3] = 0x80030005
    elif n in ('ssr', 'ssl', 'ssa8l', 'ssa8b', 'ssai'):
        p.after.append(rsr(3, 9))
        p.expected[9] = {'ssr': 5, 'ssl': 27, 'ssa8l': 8, 'ssa8b': 24, 'ssai': 3}[n]
    elif n == 'rsil':
        p.after.append(rsr(230, 9))
        p.expected = {3: 0, 9: 2}
    elif n in ('andb', 'andbc', 'orb', 'orbc', 'xorb', 'any4', 'any8', 'all4', 'all8'):
        p.set_sr(4, 16)
        p.after.append(rsr(4, 9))
        p.expected[9] = 16 if n in ('andb', 'all4', 'all8') else 24
    elif n in ('setb_expstate', 'clrb_expstate', 'wrmsk_expstate'):
        p.literal(15, 8 if n.startswith('clrb') else 0)
        p.emit(p.bases['wur.expstate'] | 0xf0)
        p.after.append(p.bases['rur.expstate'] | 0x9000)
        p.expected[9] = {'setb_expstate': 8, 'clrb_expstate': 0,
                         'wrmsk_expstate': p.initial & 0x80030005}[n]
    elif n == 'read_impwire':
        p.expected[3] = 0x80010008 if p.app else 0x42000001
        p.inputs = [('impwire', bit, 1) for bit in range(32)
                    if p.expected[3] & (1 << bit)]
        p.inputs.extend([('impwire', 5, 1), ('impwire', 5, 0)])
    elif 'tlb' in n:
        # Region zero starts with attribute 2. Leave the ROM and DRAM
        # regions in use by the fixture alone. Read back both writes.
        p.literal(4, 0)
        p.literal(3, 3)
        if n.startswith('w'):
            p.after.append(p.bases['r' + n[1:] + '1'] | 0x490)
            p.expected[9] = 3
        p.expected[3] = {'p': 1, 'i': 3, 'w': 3, 'r': 2 if n.endswith('1') else 0}[n[0]]
        p.kind = 'region'
    elif n in ('wer', 'rer'):
        p.literal(4, 0)
        p.kind = 'unmapped'
        if n == 'rer':
            p.expected[3] = 0
    elif n in ('memw', 'isync', 'rsync', 'esync', 'extw', 'dsync', 'excw',
               'nop', 'nop.n', 'simcall'):
        p.kind = 'ordering'
    else:
        arithmetic(p)


def sample(vm, stream, fixtures, mode):
    cpus = qmp(stream, 'query-cpus-fast')
    need(len(cpus) == 2 and len({x['thread-id'] for x in cpus}) ==
         (2 if mode == 'multi' else 1), 'vCPU threads')
    for p in fixtures:
        vm.write(p.address, p.seed)
        vm.write(DRAM + 4 * (2 + p.app * 10), 0xbad0cafe)
        for line, pin, level in p.inputs:
            vm.command(f'set_irq_in /machine/soc/cpu{p.app} {line} {pin} {level}')
    release(vm)
    qmp(stream, 'cont')
    deadline = time.monotonic() + 1.5
    while time.monotonic() < deadline:
        if vm.read(DRAM) == PRO_DONE and vm.read(DRAM + 4) == APP_DONE:
            break
        time.sleep(.002)
    qmp(stream, 'stop')
    need(not qmp(stream, 'query-status')['running'], 'VM still running')
    words = [vm.read(DRAM + 4 * i) for i in range(22)]
    need(words[:2] == [PRO_DONE, APP_DONE], f'incomplete exchange {words}')
    results = []
    for p in fixtures:
        start = 2 + p.app * 10
        row = words[start:start + 10]
        peer = words[2 + (1 - p.app) * 10]
        need(peer != 0xbad0cafe and row[6:9] == [words[p.app], words[1 - p.app], peer],
             f'peer flag/payload mismatch {words}')
        results.append(row + [vm.read(p.address)])
    return results


def validate(p, row):
    regs = dict(zip((3, 9, 7, 8, 13, 6), row))
    desired = {13: 0, **p.expected}
    for reg, value in desired.items():
        need(regs[reg] == value,
             f'a{reg} expected {value:#x} found {regs[reg]:#x}, {row}')
    need(row[-1] == p.wanted_mem, f'memory expected {p.wanted_mem:#x}, {row}')
    need(0 < regs[7] < regs[8] < row[9], f'CCOUNT window or peer sample {row}')
    if p.kind == 'counter':
        if p.name.startswith('rsr'):
            need(regs[3] == regs[7] + 1, f'counter read {row}')
        else:
            old = regs[7] + 1 if p.name.startswith('xsr') else 12345
            need(regs[3] == old and regs[8] == 12346, f'counter write {row}')


def execute(qemu, folder, fixtures, roms, mode):
    folder.mkdir()
    for filename, data in zip(ROM_NAMES, roms):
        (folder / filename).write_bytes(data)
    accel = {'step': 'single,one-insn-per-tb=on', 'single': 'single',
             'multi': 'multi'}[mode]
    result = {}

    def check(vm, stream, result):
        result['cores'] = sample(vm, stream, fixtures, mode)
        if mode == 'step':
            for counter in ('paired-insns', 'memory-pairs', 'ordered-groups',
                            'solo-grants', 'interleaved-groups'):
                need(qmp(stream, 'qom-get', path='/machine',
                         property='cycle-' + counter) == 0, 'batched reference')

    run_machine(qemu, folder, folder, result, ['-accel', 'tcg,thread=' + accel],
                check, ',cycle-timing=on')
    return result['cores']


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def report(out, qemu_hash, verification, started, records, failures):
    fields = ['id', 'opcode', 'encoding', 'check', *MODES, 'exchange']
    for cpu in ('pro', 'app'):
        fields.extend(cpu + '_' + k for k in ('result', 'aux', 'before', 'after', 'sync'))
    with (out / 'matrix.csv').open('x', encoding='ascii', newline='') as f:
        writer = csv.writer(f, lineterminator='\n')
        writer.writerow(fields)
        for i, entry in enumerate(records):
            name = entry['opcode']
            status = ['FAIL' if (name, m) in failures else 'ok' for m in MODES]
            values = []
            for core in entry['runs'].get('step', []):
                values.extend([f'{core[0]:08x}', f'{core[1]:08x}', *core[2:4], core[9]])
            writer.writerow([i, name, entry['encoding'], entry['kind'], *status,
                             'ok' if 'FAIL' not in status else 'check', *values])
    meta = dict(qemu_sha256=qemu_hash, table_sha256=digest(TABLE),
                controller_sha256=digest(Path(__file__)), verified=verification,
                matrix_sha256=digest(out / 'matrix.csv'),
                samples_sha256=digest(out / 'results.jsonl'),
                opcodes=len(records), completed=sum(len(e['runs']) for e in records),
                failures=failures, elapsed_s=round(time.monotonic() - started, 3))
    (out / 'summary.json').write_text(json.dumps(meta, indent=2) + '\n', encoding='ascii')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--qemu', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    tools = parser.add_mutually_exclusive_group()
    tools.add_argument('--objdump', type=Path, help='Xtensa objdump for encoding checks')
    tools.add_argument('--disassembly', type=Path,
                       help='previous objdump listing, recheck all bytes and mnemonics')
    parser.add_argument('--only', nargs='+', help='run a diagnostic subset')
    args = parser.parse_args()
    qemu = args.qemu.resolve(strict=True)
    qemu_hash = digest(qemu)
    out = args.out.resolve()
    out.mkdir(parents=True)
    need(not any(Path(name).exists() for name in ROM_NAMES), 'ROM shadow')
    bases = decoder()
    ops = {n: encoding(n, b) for n, b in bases.items()}
    verified = bool(args.objdump or args.disassembly)
    if verified:
        verify_codes(args.objdump, args.disassembly, out, ops)
    names = args.only or list(ops)
    need(set(names) <= set(ops) and len(set(names)) == len(names), 'invalid subset')
    failures = []
    records = []
    start = time.monotonic()
    with (out / 'results.jsonl').open('x', encoding='ascii', newline='\n') as log:
        for i, name in enumerate(names):
            fixtures = [Fixture(name, bases, c) for c in range(2)]
            roms = [p.build(ops[name]) for p in fixtures]
            data = packed(name, ops[name])
            need(all(r[SITE:SITE + len(data)] == data for r in roms), 'wrong ROM site')
            record = dict(opcode=name, kind=fixtures[0].kind,
                          encoding=data.hex(), runs={})
            for mode in MODES:
                try:
                    rows = execute(qemu, out / f'{i:03}-{mode}', fixtures, roms, mode)
                    record['runs'][mode] = rows
                    for p, row in zip(fixtures, rows):
                        validate(p, row)
                    need(rows == record['runs'].get('step'), f'{mode} diverged {rows}')
                except (OSError, RuntimeError) as exc:
                    failures.append((name, mode))
                    print(name, mode, str(exc)[:320], flush=True)
            records.append(record)
            print(json.dumps(record), file=log, flush=True)
            if (i + 1) % 50 == 0 or i + 1 == len(names):
                print(i + 1, 'of', len(names), 'elapsed', round(time.monotonic() - start, 1),
                      'errors', len(failures), flush=True)
    need(qemu_hash == digest(qemu), 'executable changed')
    report(out, qemu_hash, verified, start, records, failures)
    need(not failures, f'failures {failures}')


if __name__ == '__main__':
    main()
