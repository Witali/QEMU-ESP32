"""Independent pixel oracle for the named 320x240 standalone HID screen.

Read only the immutable public glyph tables, never guest text RAM or the
firmware renderer. Expected text is supplied by the synthetic test scenario.
The QEMU surface geometry is explicit; no rotation or crop search is used.
"""
import hashlib
from pathlib import Path
import re


def require(condition, message):
    if not condition:
        raise ValueError(message)


class Glyphs:
    def __init__(self, source, expected_sha256):
        data = Path(source).read_bytes()
        require(hashlib.sha256(data).hexdigest() == expected_sha256,
                'Exact immutable keyboard glyph source')
        text = data.decode('ascii')
        self.tables = {}
        for name, count in [('letters', 26), ('digits', 10)]:
            match = re.search(r'\b' + name + r'\[' + str(count) +
                              r'\]\[5\]\s*=\s*\{(.*?)\};', text, re.S)
            require(match is not None, 'Declared glyph table')
            body = match[1]
            require(re.fullmatch(r'[\s{},0-9]+', body) is not None,
                    'Literal glyph table only')
            rows = re.findall(r'\{([^{}]+)\}', body)
            values = [tuple(int(v.strip()) for v in row.split(',')) for row in rows]
            require(len(values) == count and all(len(row) == 5 and
                    all(0 <= v <= 127 for v in row) for row in values),
                    'Bounded five-column glyph tables')
            self.tables[name] = values

    def column(self, char, x):
        require(len(char) == 1 and 0 <= x < 6, 'One bounded glyph cell')
        if x == 5:
            return 0
        if 'A' <= char <= 'Z':
            return self.tables['letters'][ord(char) - ord('A')][x]
        if '0' <= char <= '9':
            return self.tables['digits'][ord(char) - ord('0')][x]
        if char == ' ':
            return 0
        if char == '-':
            return 8
        if char == ':':
            return 36 if x == 2 else 0
        if char == '/':
            return 32 >> x
        if char == '(':
            return 62 if x == 1 else 65 if x == 2 else 0
        if char == ')':
            return 62 if x == 3 else 65 if x == 2 else 0
        raise ValueError('Unsupported oracle glyph')

    def white_row(self, text):
        require(text.isascii() and len(text) <= 53, 'Bounded public screen row')
        padded = text.ljust(53)
        pixels = bytearray(320 * 8 * 3)
        for y in range(8):
            for x in range(318):
                if self.column(padded[x // 6], x % 6) & (1 << y):
                    at = (y * 320 + x) * 3
                    pixels[at:at + 3] = b'\xff\xff\xff'
        return bytes(pixels)


def read_surface(path, expected_height=284):
    """Read the exact bounded P6 emitted by QEMU's ppm_save()."""
    require(expected_height in (240, 284), 'Explicit panel/control-strip geometry')
    path = Path(path)
    require(path.stat().st_size <= 320 * 284 * 3 + 64, 'Bounded P6 file')
    data = path.read_bytes()
    header = f'P6\n320 {expected_height}\n255\n'.encode('ascii')
    require(data.startswith(header) and len(data) == len(header) + 320 * expected_height * 3,
            'Exact QEMU surface header and pixel length')
    return data[len(header):]


def compare_rows(surface, glyphs, expected):
    """Return mismatch counts only, without persisting arbitrary screen text."""
    require(len(surface) in (320 * 240 * 3, 320 * 284 * 3), 'Complete declared surface')
    require(expected and all(isinstance(row, int) and 0 <= row < 30 and row != 2
                             for row in expected), 'White panel rows only')
    result = {}
    for row, text in expected.items():
        actual = surface[row * 8 * 320 * 3:(row + 1) * 8 * 320 * 3]
        wanted = glyphs.white_row(text)
        result[row] = sum(actual[i:i + 3] != wanted[i:i + 3]
                          for i in range(0, len(wanted), 3))
    return result
