#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run additional two-core LX6 programs in all three cycle schedulers."""
import argparse
import json
from pathlib import Path
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_esp32_lx6 import (
    BASE, MODES, ROM_NAMES, SITE, Fixture, decoder, digest, execute, need,
    rsr, validate, wsr,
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


def cases(bases):
    for name in ('lddr32.p', 'sddr32.p'):
        yield name, name, bases[name] | 0x600, debug
    for name in ('rfdo', 'rfdd'):
        yield name, name, bases[name], debug
        yield name + '-leave', name, bases[name], leave
    yield 'ur-isolation', 'rur.f64r_lo', bases['rur.f64r_lo'] | 0x3000, independent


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
    need(original == digest(qemu), 'executable changed')
    meta = dict(qemu_sha256=original, controller_sha256=digest(Path(__file__)),
                failures=failures, cases=results)
    (out / 'summary.json').write_text(json.dumps(meta, indent=2) + '\n', encoding='ascii')
    print(len(results), 'cases', len(results) * len(MODES), 'VMs', len(failures), 'errors')
    need(not failures, 'extension tests failed')


if __name__ == '__main__':
    main()
