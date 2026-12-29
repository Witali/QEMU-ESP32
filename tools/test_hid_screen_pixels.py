#!/usr/bin/env python3
"""Pure preflight of every media-controller label; no process/device access."""
import argparse
import ast
import json
from pathlib import Path
import re

from hid_screen_pixels import Glyphs, compare_rows


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def expected_labels(controller):
    tree = ast.parse(Path(controller).read_bytes())
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign):
            for target in node.targets:
                if isinstance(target, ast.Name) and target.id in ('CONSUMER', 'SYSTEM'):
                    values[target.id] = ast.literal_eval(node.value)
    check(set(values) == {'CONSUMER', 'SYSTEM'}, 'Declared immutable control scenarios')
    labels = []
    for node in ast.walk(tree):
        if not isinstance(node, ast.Call) or not isinstance(node.func, ast.Name) or node.func.id != 'screen':
            continue
        check(len(node.args) >= 2 and isinstance(node.args[1], ast.Dict), 'Explicit expected LCD row map')
        for value in node.args[1].values:
            if isinstance(value, ast.Constant) and isinstance(value.value, str):
                labels.append(value.value)
            else:
                check(isinstance(value, ast.BinOp) and isinstance(value.op, ast.Add) and
                      isinstance(value.left, ast.Constant) and value.left.value in ('PRESS ', 'RELEASE ') and
                      isinstance(value.right, ast.Name) and value.right.id == 'event',
                      'Only the explicitly expanded control-event label is dynamic')
    for selector, name in values['CONSUMER']:
        labels.extend(f'{verb} 000C:{selector:04X} {name}' for verb in ('PRESS', 'RELEASE'))
    for _, usage, name in values['SYSTEM']:
        labels.extend(f'{verb} 0001:{usage:04X} {name}' for verb in ('PRESS', 'RELEASE'))
    check(len(values['CONSUMER']) == 12 and len(values['SYSTEM']) == 3, 'Declared media fixture coverage')
    return sorted(set(labels))


def preflight(glyph_source, glyph_sha256, controller):
    glyphs = Glyphs(glyph_source, glyph_sha256)
    source = re.sub(r'\s+', '', Path(glyph_source).read_text(encoding='ascii'))
    check("case'(':returnx==1?62:x==2?65:0;" in source and
          "case')':returnx==3?62:x==2?65:0;" in source,
          'Exact parenthesis definitions in the pinned compiled firmware glyph source')
    labels = expected_labels(controller)
    characters = set(''.join(labels))
    check({'(', ')'} <= characters, 'Keyboard rows exercise parentheses')
    for label in labels:
        check(len(glyphs.white_row(label)) == 320 * 8 * 3, 'Every expected row renders completely')
    for char in characters:
        for x in range(6):
            glyphs.column(char, x)  # Any unsupported expected character fails here, before a VM.
    check([glyphs.column('(', x) for x in range(6)] == [0, 62, 65, 0, 0, 0], 'Opening parenthesis columns')
    check([glyphs.column(')', x) for x in range(6)] == [0, 0, 65, 62, 0, 0], 'Closing parenthesis columns')
    # Independent literal pixel positions from the public 5-column glyph data.
    white = [(1, y) for y in range(1, 6)] + [(2, 0), (2, 6)]
    white += [(9, y) for y in range(1, 6)] + [(8, 0), (8, 6)]
    expected = bytearray(320 * 8 * 3)
    for x, y in white:
        at = (y * 320 + x) * 3
        expected[at:at + 3] = b'\xff\xff\xff'
    check(glyphs.white_row('()') == expected, 'Exact independent parenthesis raster')
    surface = bytearray(320 * 284 * 3)
    surface[3 * 7680:4 * 7680] = expected
    check(compare_rows(surface, glyphs, {3: '()'}) == {3: 0}, 'Correct parenthesis surface accepted')
    surface[3 * 7680 + 2 * 3] ^= 255
    check(compare_rows(surface, glyphs, {3: '()'}) == {3: 1}, 'One corrupt parenthesis pixel rejected')
    try:
        glyphs.white_row('@')
    except ValueError:
        pass
    else:
        raise AssertionError('Unsupported non-scenario glyph must still fail closed')
    return dict(passed=True, expectedLabels=len(labels), expectedCharacters=len(characters),
                completeLabelCoverage=True, exactParenthesisPixels=True, corruptPixelRejected=True,
                vmRuns=0, deviceRuns=0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--glyph', type=Path, required=True)
    parser.add_argument('--glyph-sha256', required=True)
    args = parser.parse_args()
    result = preflight(args.glyph, args.glyph_sha256,
                       Path(__file__).with_name('test_bt_media_lcd_guest.py'))
    print(json.dumps(result))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
