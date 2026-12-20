#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Build and optionally collect a fixed ESP32 RAM-only DSP test. Requires esptool 4."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import time
import zlib

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from vectors import forms, instruction, vectors

ADDR = 0x40090000
TAG = b'FLX6DPF1'


def require(cond, description):
    if not cond:
        raise RuntimeError(description)


def build(out, prefix, inputs, ops):
    def run(tool, *args):
        return subprocess.check_output([prefix + tool, *args], cwd=out,
                                       timeout=30, text=True)
    lines = ['.align 4', 'table:'] + [f'.word insn{i}' for i in range(len(ops))]
    for i, (op, args, t) in enumerate(ops):
        lines += [f'insn{i}:', f'{op} {args}']
        if t:
            lines.append('or a4,a6,a6')
        lines.append('j capture')
    (out / 'ops.inc').write_text('\n'.join(lines) + '\n', encoding='ascii')
    header = [f'#define NOPS {len(ops)}', f'#define NINPUTS {len(inputs)}',
              'static const uint32_t inputs[][7] = {']
    for row in inputs:
        header.append('{' + ','.join(hex(v) for v in row) + '},')
    (out / 'vectors.h').write_text('\n'.join(header) + '\n};\n', encoding='ascii')
    run('gcc', '-mabi=call0', '-Os', '-fno-builtin', '-ffreestanding',
        '-fno-stack-protector', '-nostdlib', '-I.', '-Wl,--no-relax',
        '-T', HERE / 'probe.ld', HERE / 'probe.S', HERE / 'probe.c', '-o', 'probe.elf')
    run('objcopy', '-O', 'binary', '-j', '.iram', 'probe.elf', 'probe.bin')
    symbols = run('nm', 'probe.elf')
    dis = run('objdump', '-d', 'probe.elf')
    (out / 'dis.txt').write_text(dis, encoding='ascii')
    for i, (op, args, _) in enumerate(ops):
        found = re.search(rf'<insn{i}>:\s+\w+:\s+([0-9a-f]+)\s+([.\w]+)([^\n]*)', dis)
        require(found and found[2] == op and found[3].replace(' ', '').strip() == args
                and int(found[1], 16) == instruction(op, args),
                f'disassembly {op} {args} {found and found[0]}')
    entry = int(re.search(r'(\w+) T pro_entry', symbols)[1], 16)
    image = (out / 'probe.bin').read_bytes()
    require(0 < len(image) <= 32768 and len(image) % 4 == 0 and
            ADDR <= entry < ADDR + len(image), 'IRAM range')
    return image, entry


def collect(port, image, entry, size):
    from esptool.targets.esp32 import ESP32ROM
    return transfer(ESP32ROM(port, 115200), image, entry, size)


def transfer(rom, image, entry, size):
    serial = rom._port
    try:
        rom.connect(attempts=2, warnings=False)
        require(rom.read_reg(rom.CHIP_DETECT_MAGIC_REG_ADDR) == rom.MAGIC_VALUE and
                'Dual Core' in rom.get_chip_features(), 'classic dual-core ESP32 required')
        block = 1024
        rom.mem_begin(len(image), (len(image) + block - 1) // block, block, ADDR)
        for i in range(0, len(image), block):
            rom.mem_block(image[i:i + block], i // block)
        rom.mem_finish(entry)
        serial.timeout = .25
        deadline = time.monotonic() + 4
        buf = bytearray()
        while time.monotonic() < deadline and TAG not in buf:
            buf.extend(serial.read(64))
        require(TAG in buf, 'no two-core start marker')
        data = buf[buf.index(TAG) + len(TAG):]
        deadline = time.monotonic() + 4 + size / 9500
        while len(data) < size and time.monotonic() < deadline:
            data.extend(serial.read(min(size - len(data), 4096)))
        require(len(data) == size, f'short run {len(data)} of {size}')
        return bytes(data)
    finally:
        try:
            serial.reset_input_buffer()
            rom.hard_reset()
            serial.timeout = .25
            end = time.monotonic() + 5
            boot = bytearray()
            while time.monotonic() < end and b'entry 0x' not in boot:
                boot.extend(serial.read(256))
            require(b'SPI_FAST_FLASH_BOOT' in boot and b'entry 0x' in boot,
                    'normal flash boot not confirmed')
        finally:
            serial.close()


def validate(data, inputs, ops, group, digest):
    require(len(data) == 28 + len(ops) * len(inputs) * 20, 'record count')
    pro, app, n, count, input_crc = struct.unpack_from('<5I', data)
    diff, crc = struct.unpack_from('<2I', data, len(data) - 8)
    require(zlib.crc32(data[:-4]) == crc, 'CRC mismatch')
    require((pro, app, n, count) == (0xcdcd, 0xabab, len(inputs), len(ops)), 'header')
    require(input_crc == zlib.crc32(b''.join(struct.pack('<7I', *v) for v in inputs)),
            'input CRC mismatch')
    require(not diff, f'core mismatch count {diff}')
    rows = list(struct.iter_unpack('<5I', data[20:-8]))
    for i, row in enumerate(inputs):
        require(rows[i * count] == (row[0], *row[3:]), f'control {i}')
    return dict(image_sha256=digest, group=group, crc=crc, differences=diff,
                inputs=inputs, forms=ops, results=rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prefix', required=True, help='Xtensa tool prefix ending in -')
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--group', default='smoke')
    parser.add_argument('--port', help='reset this board and run in RAM at 115200')
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True)
    ops = list(forms())
    inputs = vectors(args.group)
    image, entry = build(out, args.prefix, inputs, ops)
    digest = hashlib.sha256(image).hexdigest()
    print(len(image), 'IRAM bytes', len(ops), 'forms', len(inputs), 'vectors', digest,
          flush=True)
    if not args.port:
        return
    data = collect(args.port, image, entry, 28 + len(ops) * len(inputs) * 20)
    print('Flash boot and entry marker confirmed', flush=True)
    result = validate(data, inputs, ops, args.group, digest)
    (out / 'results.json').write_text(json.dumps(result), encoding='ascii')
    print(len(result['results']), 'matching pairs, CRC and controls OK')


if __name__ == '__main__':
    main()
