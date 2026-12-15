#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Prepare a private wire observer or match a complete game LCD to its input."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from check_cyd_square_frame import lcd, REGIONS


def prepare(output):
    source = (ROOT / 'hw/display/st7789.c').read_text(encoding='utf-8')
    header = (HERE / 'wire-observer.h').read_text(encoding='utf-8')
    start = 'static void st7789_transfer_buf('
    before = '    size_t offset = 0;\n'
    if source.count(start) != 1:
        raise ValueError('unexpected panel transfer definition')
    prefix, body = source.split(start)
    if body.count(before) != 1:
        raise ValueError('unexpected transfer entry')
    hook = '\n    if (s->square) {\n        square_wire_observe(s->dc, tx, len);\n    }\n'
    result = prefix + header + '\n' + start + body.replace(before, before + hook, 1)
    with output.open('xb') as stream:
        stream.write(result.encode('utf-8'))
    print(hashlib.sha256(result.encode('utf-8')).hexdigest())


def match(capture, log, gradient=False):
    pixels = lcd(capture, 240)
    digest = hashlib.sha256(pixels).hexdigest()
    spans = {name: pixels[a * 720:b * 720] for name, (a, b) in REGIONS.items()}
    layout = not any(spans['top'] + spans['bottom']) and any(spans['field'])
    matches = []
    count = 0
    with log.open('rb') as stream:
        for line in stream:
            if not line.startswith(b'CYD_WIRE_RGB '):
                continue
            row = re.fullmatch(rb'CYD_WIRE_RGB ([0-9]+) ([0-9a-f]{64})\r?\n', line)
            if not row or int(row[1]) != count + 1:
                raise ValueError('invalid or nonconsecutive frame records')
            count += 1
            if row[2].decode('ascii') == digest:
                matches.append(count)
    valid = layout
    if gradient:
        expected = bytearray()
        for y in range(240):
            for x in range(240):
                expected.extend((x % 32 * 255 // 31, y % 64 * 255 // 63,
                                 (x // 32 + 8 * (y // 64)) * 255 // 31))
        valid = pixels == expected
    return dict(passed=valid and bool(matches), lcd_sha256=digest,
                frames=count, matching_frames=matches, game_layout=layout,
                mode='synthetic-gradient' if gradient else 'game',
                regions={name: hashlib.sha256(data).hexdigest()
                         for name, data in spans.items()})


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(required=True, dest='action')
    actions.add_parser('prepare').add_argument('output', type=Path)
    check = actions.add_parser('match')
    check.add_argument('capture', type=Path)
    check.add_argument('log', type=Path)
    check.add_argument('--synthetic-gradient', action='store_true')
    args = parser.parse_args()
    if args.action == 'prepare':
        prepare(args.output)
    else:
        report = match(args.capture, args.log, args.synthetic_gradient)
        print(json.dumps(report, indent=2))
        raise SystemExit(0 if report['passed'] else 1)
