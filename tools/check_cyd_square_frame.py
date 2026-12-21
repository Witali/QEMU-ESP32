#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare a native CYD QMP dump to one independently matched game frame."""

import argparse
import hashlib
import json
from pathlib import Path
import struct


REGIONS = {'top': (0, 6), 'header': (6, 22), 'field': (22, 206),
           'footer': (206, 234), 'bottom': (234, 240)}


def lcd(path, width):
    magic, size, depth, rgb = path.read_bytes().split(b'\n', 3)
    if (magic, size, depth) != (b'P6', f'{width} 284'.encode(), b'255'):
        raise ValueError(f'expected a full {width}x284 QMP P6 console')
    if len(rgb) != width * 284 * 3:
        raise ValueError('incorrect console byte count')
    # Only the independently matched legacy reference can have a 320 stride.
    return b''.join(rgb[y * width * 3:(y * width + 240) * 3] for y in range(240))


def wire_pixels(path):
    data = path.read_bytes()
    if len(data) != 240 * 240 * 2:
        raise ValueError('expected exactly one MSB-first RGB565 frame')
    rgb = bytearray()
    for (p,) in struct.iter_unpack('>H', data):
        rgb.extend(((p >> 11) * 255 // 31, ((p >> 5) & 63) * 255 // 63,
                    (p & 31) * 255 // 31))
    return bytes(rgb)


def compare(actual, reference):
    regions = {}
    for name, (start, end) in REGIONS.items():
        span = slice(start * 720, end * 720)
        observed, target = actual[span], reference[span]
        mismatches = sum(observed[i:i + 3] != target[i:i + 3]
                         for i in range(0, len(observed), 3))
        valid = any(target) if name == 'field' else True
        if name in ('top', 'bottom'):
            valid = not any(target)
        regions[name] = dict(pixels=len(target) // 3, mismatches=mismatches,
                             valid_reference=valid)
    return dict(passed=all(r['valid_reference'] and not r['mismatches']
                           for r in regions.values()),
                native_sha256=hashlib.sha256(actual).hexdigest(),
                reference_sha256=hashlib.sha256(reference).hexdigest(),
                regions=regions)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--native', type=Path, required=True)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--legacy', type=Path, help='matched 320x284 square-firmware console')
    source.add_argument('--wire', type=Path, help='matched guest RGB565 output before SPI')
    args = parser.parse_args()
    actual = lcd(args.native, 240)
    reference = lcd(args.legacy, 320) if args.legacy else wire_pixels(args.wire)
    report = compare(actual, reference)
    report['reference_kind'] = 'legacy' if args.legacy else 'wire'
    print(json.dumps(report, indent=2))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
