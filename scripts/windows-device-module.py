#!/usr/bin/env python3
"""Bind a Windows QOM device DLL to its linked host, including data imports."""
# SPDX-License-Identifier: GPL-2.0-or-later

import argparse
import hashlib
from pathlib import Path
import re
import struct
import subprocess


def pe_exports(data):
    """Return (pointer bits, [(name, is_data)]) from a bounded PE image."""
    def unpack(fmt, offset):
        size = struct.calcsize(fmt)
        if offset < 0 or offset > len(data) - size:
            raise ValueError('Truncated PE image')
        return struct.unpack_from(fmt, data, offset)

    if data[:2] != b'MZ':
        raise ValueError('Host is not a PE executable')
    pe, = unpack('<I', 0x3c)
    if data[pe:pe + 4] != b'PE\0\0':
        raise ValueError('Missing PE signature')
    machine, section_count, _, _, _, optional_size, characteristics = unpack('<HHIIIHH', pe + 4)
    if not characteristics & 2 or characteristics & 0x2000:
        raise ValueError('Host must be an executable image, not a DLL')
    optional = pe + 24
    magic, = unpack('<H', optional)
    if magic not in (0x10b, 0x20b):
        raise ValueError('Unsupported PE optional header')
    bits = 64 if magic == 0x20b else 32
    if machine != (0x8664 if bits == 64 else 0x14c):
        raise ValueError('Unsupported or inconsistent PE machine')
    directory = optional + (112 if bits == 64 else 96)
    if directory + 8 > optional + optional_size:
        raise ValueError('PE has no export directory')
    directory_count, = unpack('<I', directory - 4)
    if directory_count < 1:
        raise ValueError('PE has no export directory')
    export_rva, export_size = unpack('<II', directory)
    sections = []
    for i in range(section_count):
        header = optional + optional_size + i * 40
        virtual_size, rva, raw_size, raw_offset = unpack('<IIII', header + 8)
        flags, = unpack('<I', header + 36)
        if raw_offset > len(data) or raw_size > len(data) - raw_offset:
            raise ValueError('Truncated PE section')
        for previous_rva, previous_virtual, previous_raw, previous_offset, _ in sections:
            if (max(rva, previous_rva) <
                    min(rva + max(virtual_size, raw_size),
                        previous_rva + max(previous_virtual, previous_raw)) or
                    (raw_size and previous_raw and max(raw_offset, previous_offset) <
                     min(raw_offset + raw_size, previous_offset + previous_raw))):
                raise ValueError('Ambiguous overlapping PE sections')
        sections.append((rva, virtual_size, raw_size, raw_offset, flags))

    def resolve(rva, size):
        for start, _, raw_size, raw_offset, _ in sections:
            offset = rva - start
            if 0 <= offset <= raw_size and size <= raw_size - offset:
                file_offset = raw_offset + offset
                if file_offset <= len(data) - size:
                    return file_offset
        raise ValueError('Invalid PE RVA or extent')

    if not export_rva or export_size < 40:
        raise ValueError('Host has no exports; enable Windows device modules')
    table = resolve(export_rva, 40)
    functions, names, function_rva, name_rva, ordinal_rva = unpack('<IIIII', table + 20)
    function_table = resolve(function_rva, functions * 4)
    name_table = resolve(name_rva, names * 4)
    ordinal_table = resolve(ordinal_rva, names * 2)
    exports = []
    for i in range(names):
        name_start, = unpack('<I', name_table + i * 4)
        # Resolve each byte: an unterminated name may not run out of its section.
        encoded = bytearray()
        for j in range(4096):
            byte = data[resolve(name_start + j, 1)]
            if not byte:
                break
            encoded.append(byte)
        else:
            raise ValueError('Overlong PE export name')
        name = encoded.decode('ascii')
        if not re.fullmatch(r'[A-Za-z_][A-Za-z0-9_.$@?]*', name):
            raise ValueError('Unsupported PE export name')
        ordinal, = unpack('<H', ordinal_table + i * 2)
        if ordinal >= functions:
            raise ValueError('Invalid export ordinal')
        address, = unpack('<I', function_table + ordinal * 4)
        if export_rva <= address < export_rva + export_size:
            raise ValueError('Forwarded exports are not supported')
        for start, virtual_size, raw_size, _, flags in sections:
            if start <= address < start + max(virtual_size, raw_size):
                exports.append((name, not bool(flags & 0x20000000)))
                break
        else:
            raise ValueError('Export does not belong to a PE section')
    if len(set(name for name, _ in exports)) != len(exports):
        raise ValueError('Duplicate PE export name')
    return bits, sorted(exports)


def write_changed(path, content):
    if not path.exists() or path.read_bytes() != content:
        path.write_bytes(content)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--host', type=Path, required=True)
    parser.add_argument('--dlltool', required=True)
    parser.add_argument('--implib', type=Path, required=True)
    parser.add_argument('--header', type=Path, required=True)
    args = parser.parse_args()
    data = args.host.read_bytes()
    bits, exports = pe_exports(data)
    digest = hashlib.sha256(data).hexdigest()
    definition = args.implib.with_suffix('.def')
    write_changed(definition, ('EXPORTS\n' + ''.join(
        '"' + name + '"' + (' DATA' if is_data else '') + '\n'
        for name, is_data in exports)).encode('ascii'))
    subprocess.run([args.dlltool, '--input-def', str(definition),
                    '--output-lib', str(args.implib), '--dllname', args.host.name,
                    '--deterministic-libraries'], check=True, timeout=120)
    write_changed(args.header, (
        '/* Generated from the exact paired host executable. */\n'
        '#undef CONFIG_STAMP\n'
        f'#define CONFIG_STAMP _{digest}\n'
        f'#define QEMU_DEVICE_MODULE_HOST_SHA256 "{digest}"\n'
        f'#define QEMU_DEVICE_MODULE_HOST_BITS {bits}\n').encode('ascii'))


if __name__ == '__main__':
    main()
