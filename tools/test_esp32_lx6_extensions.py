#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run additional two-core LX6 programs in all three cycle schedulers."""
import argparse
import json
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_esp32_cycles import run_machine
from test_esp32_lx6 import (
    BASE, DFP, DFP_BASE, MODES, ROM_NAMES, SITE, Fixture, decoder, digest,
    encoding, execute, move, need, rsr, sample, validate, wsr,
)


def debug(p):
    p.inputs.append(('ocd-mode', 0, 1))
    if p.name == 'lddr32.p':
        p.set_sr(104, 0x123)
        p.after.append(rsr(104, 9))
        p.expected.update({6: p.scratch + 4, 9: p.seed})
    elif p.name == 'sddr32.p':
        p.emit(wsr(104, 3))
        p.after.append(rsr(104, 9))
        p.expected.update({6: p.scratch + 4, 9: p.initial})
        p.wanted_mem = p.initial
    elif p.name == 'rfdo':
        p.set_sr(198, 2)
        p.set_sr(182, BASE + SITE + 12)
        p.transfer = True
        p.after.append(rsr(230, 9))
        p.expected = {3: p.initial + 2, 9: 2}
    else:
        p.set_sr(182, 0x12345678)
        p.expected = {3: 0x12345678, 9: 0, 13: 1}


def leave(p):
    debug(p)
    # A new DDR access must trap after the return, even if the input
    # hasn't been driven low yet. The debug vector is the RFDD target.
    if p.name == 'rfdo':
        p.set_sr(182, BASE + SITE + 15)
        p.after.insert(0, p.bases['sddr32.p'] | 0x600)
        target = SITE + 18  # RSR CCOUNT
    else:
        target = 0x280
        p.code[target:target + 3] = (p.bases['sddr32.p'] | 0x600).to_bytes(3, 'little')
    p.expected = {3: BASE + target, 9: 0, 13: 1, 6: p.scratch}


def independent(p):
    for i, key in enumerate(('f64r_lo', 'f64r_hi', 'f64s')):
        value = 0x81234567 ^ (i << 24) ^ (p.app << 30)
        p.literal(15, value)
        p.emit(p.bases['wur.' + key] | 0xf0)
        p.expected[(3, 9, 6)[i]] = value
    p.after.extend([p.bases['rur.f64r_hi'] | 0x9000, p.bases['rur.f64s'] | 0x6000])


def dfp_shift(p):
    """An earlier SSL must not supply SLL's shift after CMPH or NORM."""
    _, s, t, _, _, flags, _ = DFP_BASE
    p.literal(5, s)
    p.literal(6, t)
    p.literal(15, flags)
    p.emit(p.bases['wur.f64s'] | 0xf0)
    # Keep the three instructions adjacent and away from the CCOUNT probes.
    p.after.extend([move(12, 4), encoding('ssl', p.bases['ssl']),
                    encoding(p.name, p.bases[p.name]),
                    p.bases['sll'] | 0x3c00, rsr(3, 9)])
    sar = 1 if p.name == 'f64cmph' else 32
    p.expected = {3: (0x80030005 << (32 - sar)) & 0xffffffff, 9: sar}


def dfp_add_chain(p):
    # ADDC a6,a6,1,0 initializes a carry consumed by ADDC a6,a5,0,0.
    p.literal(6, 0x80000000 if p.app else 0)
    p.literal(5, 42)
    p.literal(15, 0x80000)
    p.emit(p.bases['wur.f64s'] | 0xf0)
    p.after.extend([encoding(p.name, p.bases[p.name]), move(3, 6),
                    p.bases['rur.f64s'] | 0x9000])
    p.expected = {3: 42 + p.app, 9: 0x80000}


def dfp_compare_chain(p):
    # Equal high words. Only the comparison of low words distinguishes CPUs.
    p.literal(5, 2 if p.app else 1)
    p.literal(6, 1 if p.app else 2)
    p.literal(12, 0x3ff00000)
    p.after.extend([move(5, 12), move(6, 12),
                    encoding('f64cmph', p.bases['f64cmph']) | (5 << 20),
                    move(3, 4)])
    p.expected = {3: int(not p.app), 9: 0}


def cp_disabled(p):
    p.set_sr(224, 0)
    p.expected = {3: BASE + SITE, 9: 32, 13: 1}


def mixed_debug(p):
    # Enabling OCD on one core must not allow its peer to access DDR.
    if p.app:
        debug(p)
    else:
        p.emit(wsr(104, 3))
        p.expected = {3: BASE + SITE, 9: 0, 13: 1, 6: p.scratch}


def sequence(bases, kind):
    """Encode the actual assembly macros used by the Xtensa TCG tests."""
    macro = {'div': 'divs_seq', 'sqrt': 'sqrt_seq'}[kind]
    path = Path(__file__).resolve().parents[1] / f'tests/tcg/xtensa/test_fp0_{kind}.S'
    source = path.read_text(encoding='ascii')
    lines = source.split(macro, 1)[1].split('.endm', 1)[0].splitlines()
    names = [x.strip() for x in lines[0].split(',')]
    regs = {'\\' + key: i for i, key in enumerate(names)}
    need(len(regs) == len(names) <= 16, 'macro operands')
    words = []
    for line in lines[1:]:
        name, args = line.split(None, 1)
        fields = [regs[x] if x in regs else int(x) for x in args.split(', ')]
        need(2 <= len(fields) <= 3 and all(0 <= x < 16 for x in fields), line)
        words.append(bases[name] | sum(x << shift for x, shift in
                                      zip(fields, (12, 8, 4))))
    need(len(words) == (25 if kind == 'div' else 29), 'unexpected sequence')
    return words


def fp_program(words, values, result, flags, rounding=0, sticky=0):
    def prepare(p):
        for register, value in (('fcr', rounding), ('fsr', sticky)):
            p.literal(15, value)
            p.emit(p.bases['wur.' + register] | 0xf0)
        for i, value in enumerate(values):
            p.literal(15, value)
            p.emit(p.bases['wfr'] | i << 12 | 0xf00)
        p.after.extend(words[1:])
        p.after.extend([p.bases['rfr'] | 0x3000, p.bases['rur.fsr'] | 0x9000])
        p.expected = {3: result, 9: flags | sticky}
    return prepare


def arithmetic_cases(bases):
    # Four FCR modes in the order nearest, toward zero, +infinity, -infinity.
    # The first eight cases use the independent test_fp0_* expected values.
    inf, nan, one, hi = 0x7f800000, 0x7fc00000, 0x3f800000, 0x7f7fffff
    examples = [
        ('thirds', [0x40000000, 0x40400000],
         [0x3f2aaaab, 0x3f2aaaaa, 0x3f2aaaab, 0x3f2aaaaa], 0x80),
        ('pole', [one, 0], [inf] * 4, 0x400),
        ('indeterminate', [0, 0], [nan] * 4, 0x800),
        ('overflow', [hi, 0x3f000000], [inf, hi, inf, hi], 0x280),
        ('underflow', [0x3f000000, hi], [0x100000] * 2 + [0x100001, 0x100000], 0x180),
        ('sqrt2', [0x40000000], [0x3fb504f3] * 2 + [0x3fb504f4, 0x3fb504f3], 0x80),
        ('sqrt1', [one], [one] * 4, 0),
        ('negative', [one | 1 << 31], [nan] * 4, 0x800),
        ('sqrt-negzero', [0x80000000], [0x80000000] * 4, 0),
        ('sqrt-subnormal', [2], [0x1a800000] * 4, 0),
        ('signed-pole', [one, 0x80000000], [0xff800000] * 4, 0x400),
        ('exact-tiny', [1, one], [1] * 4, 0),
        ('tiny-tie', [1, 0x40000000], [0, 0, 1, 0], 0x180),
        ('negative-scale', [0xbe800000, 0x41000000], [0xbd000000] * 4, 0),
        ('positive-scale', [0x42800000, 0x3e800000], [0x43800000] * 4, 0),
        ('sqrt-near4', [0x407fffff],
         [0x3fffffff, 0x3fffffff, 0x40000000, 0x3fffffff], 0x80),
        ('sqrt-neg-large', [0xff7fffff], [nan] * 4, 0x800),
        ('divide-infinities', [inf, inf], [nan] * 4, 0x800),
        ('negative-underflow', [0x80000001, hi],
         [0x80000000] * 3 + [0x80000001], 0x180),
        ('negative-overflow', [hi | 1 << 31, 1],
         [0xff800000, 0xff7fffff, 0xff7fffff, 0xff800000], 0x280),
    ]
    div, sqrt = sequence(bases, 'div'), sequence(bases, 'sqrt')
    for label, args, results, flags in examples:
        words = div if len(args) == 2 else sqrt
        for rm, result in enumerate(results):
            yield f'{label}-{rm}', 'seq', words[0], fp_program(
                words, [0] + args, result, flags, rm)

    for label, name, args, result, flags in (
        ('recip-zero', 'recip0.s', [0, 0], inf, 0x400),
        ('recip-exact', 'recip0.s', [0, 0xc1000000], 0xbe000000, 0),
        ('recip-inexact', 'recip0.s', [0, 0x40100000], 0x3ee38000, 0x80),
        ('rsqrt-zero', 'rsqrt0.s', [0, 0x80000000], 0xff800000, 0x400),
        ('rsqrt-exact', 'rsqrt0.s', [0, 0x41800000], 0x3e800000, 0),
        ('rsqrt-invalid', 'rsqrt0.s', [0, 0xbf800000], nan, 0x800),
        ('nexp-tiny', 'nexp01.s', [0, 1], 0xc0000000, 0),
        ('nexp-zero', 'nexp01.s', [0, 0x80000000], 0x40000000, 0),
        ('nexp-inf', 'nexp01.s', [0, inf], 0xbf800000, 0),
        ('nexp-nan', 'nexp01.s', [0, nan], 0xbfc00000, 0),
        ('exp-sign', 'addexp.s', [0x40200000, 0xbf000000], 0xbfa00000, 0),
        ('div-seed', 'div0.s', [0, 0xc1800000], 0xbf800000, 0),
        ('sqrt-seed', 'sqrt0.s', [0, 0x41800000], one, 0),
        ('maddn-tie', 'maddn.s', [one, one, 0x33800000], one, 0),
        # (1 + 2^-23) * (1 - 2^-23) - 1 = -2^-46 in a fused operation.
        ('maddn-fused', 'maddn.s', [0xbf800000, one + 1, one - 2], 0xa8800000, 0),
        ('divn-tie', 'divn.s', [one, 0x33800000, one], one + 1, 0x80),
    ):
        word = bases[name] | 0x100 | (0x20 if len(args) == 3 else 0)
        yield label, name, word, fp_program([word], args, result, flags, 2, 0x200)


def cases(bases):
    for name in ('f64cmph', 'f64norm'):
        yield name + '-sar', name, bases['nop'], dfp_shift
    yield 'dfp-carry-chain', 'f64addc', bases['f64addc'] | 0x2660, dfp_add_chain
    yield 'dfp-cmp-chain', 'f64cmpl', encoding('f64cmpl', bases['f64cmpl']), dfp_compare_chain
    for name in ('lddr32.p', 'sddr32.p'):
        yield name, name, bases[name] | 0x600, debug
        yield name + '-mixed', name, bases[name] | 0x600, mixed_debug
    for name in ('rfdo', 'rfdd'):
        yield name, name, bases[name], debug
        yield name + '-leave', name, bases[name], leave
    yield 'ur-isolation', 'rur.f64r_lo', bases['rur.f64r_lo'] | 0x3000, independent
    for name in ('div0.s', 'sqrt0.s', 'recip0.s', 'rsqrt0.s', 'maddn.s', 'divn.s',
                 'mkdadj.s', 'mksadj.s', 'nexp01.s', 'addexp.s', 'addexpm.s'):
        yield name + '-disabled', name, encoding(name, bases[name]), cp_disabled
    yield from arithmetic_cases(bases)


def normal_dfp(qemu, folder, fixtures, roms, expected):
    """Ordinary TCG may translate an entire dependency chain in one TB."""
    folder.mkdir()
    for name, code in zip(ROM_NAMES, roms):
        (folder / name).write_bytes(code)

    def check(vm, stream, result):
        rows = sample(vm, stream, fixtures, 'single')
        for got, want in zip(rows, expected):
            # Exclude both local CCOUNT reads and the peer synchronization time.
            need(got[:2] + got[4:9] + got[10:] == want[:2] + want[4:9] + want[10:],
                 f'ordinary TCG result {got} differs from step {want}')

    run_machine(qemu, folder, folder, {}, ['-accel', 'tcg,thread=single'], check, '')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--qemu', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    qemu = args.qemu.resolve(strict=True)
    original = digest(qemu)
    need(not any(Path(name).exists() for name in ROM_NAMES), 'ROM shadow')
    out = args.out.resolve()
    out.mkdir(parents=True)
    bases = decoder()
    failures = []
    results = {}
    normal = []
    for label, name, word, setup in cases(bases):
        need(label not in results, 'duplicate case')
        fixtures = [Fixture(name, bases, c) for c in range(2)]
        roms = [p.build(word, setup) for p in fixtures]
        runs = results[label] = {}
        for mode in MODES:
            try:
                rows = execute(qemu, out / f'{label}-{mode}', fixtures, roms, mode)
                runs[mode] = rows
                for p, row in zip(fixtures, rows):
                    validate(p, row)
                need(rows == runs.get('step'), f'{mode} diverged {rows}')
            except (OSError, RuntimeError) as exc:
                failures.append((label, mode))
                print(label, mode, str(exc)[:240], flush=True)
        if name in DFP and 'step' in runs:
            try:
                normal_dfp(qemu, out / f'{label}-normal', fixtures, roms, runs['step'])
                normal.append(label)
            except (OSError, RuntimeError) as exc:
                failures.append((label, 'normal'))
                print(label, 'normal', str(exc)[:240], flush=True)
    need(original == digest(qemu), 'executable changed')
    meta = dict(qemu_sha256=original, controller_sha256=digest(Path(__file__)),
                failures=failures, cases=results, normal_dfp=normal)
    (out / 'summary.json').write_text(json.dumps(meta, indent=2) + '\n', encoding='ascii')
    print(len(results), 'cases', len(results) * len(MODES) + len(normal), 'VMs',
          len(failures), 'errors')
    need(not failures, 'extension tests failed')


if __name__ == '__main__':
    main()
