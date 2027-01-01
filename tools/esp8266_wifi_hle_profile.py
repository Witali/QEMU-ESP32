#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Inspect local SDK ELF entry points for an unmodified-image Wi-Fi HLE profile.

This is source/profile preparation only. It never executes, patches or rewrites
firmware, opens a network/device, or establishes a callable ABI from an address.
Output contains function-code hashes and symbol layout, never configuration or
data-section bytes. Runtime hooks and network behavior remain unimplemented.
"""

import argparse
import hashlib
import json
from pathlib import Path
import struct

MAX_ELF_BYTES = 64 * 1024 * 1024
MAX_PROFILE_BYTES = 256 * 1024
MAX_FUNCTION_BYTES = 16 * 1024
EXECUTABLE_RANGES = ((0x40000000, 0x40010000),
                     (0x40100000, 0x40108000),
                     (0x40200000, 0x40300000))
REQUIRED = (
    'esp_wifi_init', 'mac_init', 'esp_wifi_init_internal', 'esp_wifi_start',
    'esp_wifi_connect', 'esp_wifi_internal_reg_rxcb', 'ieee80211_output_pbuf',
    'ethernetif_init', 'tcpip_adapter_init', 'esp_event_send', 'pbuf_free',
)
OPTIONAL = (
    'esp_wifi_stop', 'esp_wifi_disconnect', 'esp_wifi_deinit',
    'esp_wifi_deinit_internal', 'esp_wifi_set_mode', 'esp_wifi_get_mode',
    'esp_wifi_set_config', 'esp_wifi_get_config', 'esp_wifi_set_storage',
    'esp_wifi_get_mac', 'esp_wifi_internal_tx', 'esp_wifi_internal_free_rx_buffer',
    'esp_supplicant_init', 'esp_supplicant_deinit',
    'tcpip_input', 'tcpip_adapter_sta_recv_cb', 'low_level_send_cb',
)
DATA_SYMBOLS = ('WIFI_EVENT', 'IP_EVENT', 'g_phyFuns_instance')


def need(ok, message):
    if not ok:
        raise ValueError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def executable(address, length):
    return (type(address) is int and type(length) is int and
            0 < length <= MAX_FUNCTION_BYTES and
            any(first <= address and address + length <= last
                for first, last in EXECUTABLE_RANGES))


def inspect_elf(data):
    """Bind selected symbols to bounded, executable ELF32 Xtensa load bytes."""
    need(type(data) is bytes and 52 <= len(data) <= MAX_ELF_BYTES, 'ELF input bound/type')
    header = struct.unpack_from('<16sHHIIIIIHHHHHH', data)
    ident, kind, machine, version = header[:4]
    need(ident[:7] == b'\x7fELF\x01\x01\x01' and kind == 2 and
         machine == 94 and version == 1 and header[8] == 52, 'ELF32 LE Xtensa executable required')
    phoff, shoff, phsize, phcount, shsize, shcount = (
        header[5], header[6], header[9], header[10], header[11], header[12])
    need(phsize == 32 and 0 < phcount <= 128 and phoff >= 52 and
         phoff + phsize * phcount <= len(data), 'Bounded program headers')
    need(shsize == 40 and 0 < shcount <= 4096 and shoff >= 52 and
         shoff + shsize * shcount <= len(data), 'Bounded section headers')
    programs = [struct.unpack_from('<8I', data, phoff + i * phsize) for i in range(phcount)]
    loads = [row for row in programs if row[0] == 1]
    for row in loads:
        need(row[4] <= row[5] and row[1] + row[4] <= len(data) and
             row[2] + row[5] <= 2**32, 'Load range outside file/address bounds')
    for index, row in enumerate(loads):
        for previous in loads[:index]:
            need(row[2] + row[5] <= previous[2] or
                 previous[2] + previous[5] <= row[2], 'Overlapping load authority')
    sections = [struct.unpack_from('<10I', data, shoff + i * shsize) for i in range(shcount)]
    symbols = {}
    selected = {value.encode('ascii') for value in REQUIRED + OPTIONAL + DATA_SYMBOLS}
    total_symbols = 0
    for section in sections:
        if section[1] != 2:  # Only the actual static symbol table.
            continue
        need(section[9] == 16 and section[5] % 16 == 0 and section[6] < shcount and
             section[4] + section[5] <= len(data), 'Symbol table bounds/shape')
        strings = sections[section[6]]
        need(strings[1] == 3 and strings[4] + strings[5] <= len(data), 'Symbol string-table authority')
        table = data[strings[4]:strings[4] + strings[5]]
        total_symbols += section[5] // 16
        need(total_symbols <= 100000, 'Symbol count bound')
        for offset in range(section[4], section[4] + section[5], 16):
            name, address, length, info, other, shindex = struct.unpack_from('<IIIBBH', data, offset)
            need(name < len(table), 'Symbol name offset')
            end = table.find(b'\0', name, min(len(table), name + 4097))
            need(end >= name, 'Bounded terminated symbol name')
            raw_name = table[name:end]
            if raw_name not in selected:
                continue
            label = raw_name.decode('ascii')
            need(0 < shindex < shcount, 'Selected symbol must be section-defined')
            entry = (address, length, info & 15)
            if label in symbols:
                need(symbols[label] == entry, 'Ambiguous selected symbol')
            symbols[label] = entry
    need(all(name in symbols for name in REQUIRED), 'Required SDK boundary symbol missing')
    functions = []
    for name in REQUIRED + OPTIONAL:
        if name not in symbols:
            continue
        address, length, symbol_type = symbols[name]
        need(symbol_type == 2 and executable(address, length), 'Selected function layout/range')
        authorities = [row for row in loads if row[6] & 1 and row[2] <= address and
                       address + length <= row[2] + row[4]]
        need(len(authorities) == 1, 'Function requires one executable file-backed load')
        row = authorities[0]
        start = row[1] + address - row[2]
        functions.append(dict(symbol=name, address=address, bytes=length,
                              codeSHA256=digest(data[start:start + length])))
    layout = []
    for name in DATA_SYMBOLS:
        if name in symbols:
            address, length, symbol_type = symbols[name]
            need(symbol_type == 1 and 0 < length <= 4096 and
                 any(row[2] <= address and address + length <= row[2] + row[5]
                     for row in loads), 'Selected data-symbol layout')
            layout.append(dict(symbol=name, address=address, bytes=length))
    result = dict(schemaVersion=1, target='esp8266', instructionSet='xtensa-lx106',
        functions=functions, missingOptional=[name for name in OPTIONAL if name not in symbols],
        dataSymbolLayout=layout, purpose='Candidate entry-code/layout inventory only',
        firmwarePatched=False, runtimeHookImplemented=False, abiQualified=False,
        guestCallbackOwnershipQualified=False, networkQualified=False,
        dataSectionContentsExported=False)
    validate_profile(result)
    return result


def validate_profile(profile):
    keys = {'schemaVersion', 'target', 'instructionSet', 'functions', 'missingOptional',
            'dataSymbolLayout', 'purpose', 'firmwarePatched', 'runtimeHookImplemented',
            'abiQualified', 'guestCallbackOwnershipQualified', 'networkQualified',
            'dataSectionContentsExported'}
    need(type(profile) is dict and set(profile) == keys and type(profile.get('schemaVersion')) is int and
         profile['schemaVersion'] == 1 and profile.get('target') == 'esp8266' and
         profile.get('instructionSet') == 'xtensa-lx106', 'Exact profile version/target')
    need(profile['purpose'] == 'Candidate entry-code/layout inventory only', 'Inventory purpose')
    for key in ('firmwarePatched', 'runtimeHookImplemented', 'abiQualified',
                'guestCallbackOwnershipQualified', 'networkQualified', 'dataSectionContentsExported'):
        need(profile.get(key) is False, 'Inventory must not claim runtime/ABI/network qualification')
    rows = profile.get('functions')
    need(type(rows) is list and len(REQUIRED) <= len(rows) <= len(REQUIRED + OPTIONAL), 'Profile function count')
    names = set()
    for row in rows:
        need(type(row) is dict and set(row) == {'symbol', 'address', 'bytes', 'codeSHA256'}, 'Function record shape')
        name, code_hash = row['symbol'], row['codeSHA256']
        need(type(name) is str and name in REQUIRED + OPTIONAL and name not in names, 'Function name identity')
        need(executable(row['address'], row['bytes']) and type(code_hash) is str and
             len(code_hash) == 64 and all(value in '0123456789abcdef' for value in code_hash),
             'Function code bound/hash')
        names.add(name)
    need(set(REQUIRED) <= names, 'Required profile boundary missing')
    missing = profile['missingOptional']
    need(type(missing) is list and all(type(name) is str and name in OPTIONAL for name in missing)
         and len(set(missing)) == len(missing) and set(missing) == set(OPTIONAL) - names,
         'Exact optional-symbol absence set')
    layout = profile['dataSymbolLayout']
    need(type(layout) is list and len(layout) <= len(DATA_SYMBOLS), 'Data-layout count')
    seen = set()
    for row in layout:
        need(type(row) is dict and set(row) == {'symbol', 'address', 'bytes'}, 'Data-layout shape')
        name, address, length = row['symbol'], row['address'], row['bytes']
        need(type(name) is str and name in DATA_SYMBOLS and name not in seen and
             type(address) is int and type(length) is int and 0 < length <= 4096 and
             (0x3ffe8000 <= address and address + length <= 0x40000000 or
              any(first <= address and address + length <= last for first, last in EXECUTABLE_RANGES)),
             'Data-layout identity/range')
        seen.add(name)


def verify_function(profile, symbol, read_memory):
    """Check current code bytes only; this never authorizes a callable HLE ABI."""
    validate_profile(profile)
    rows = [row for row in profile['functions'] if row['symbol'] == symbol]
    need(len(rows) == 1, 'Unknown or ambiguous profile function')
    row = rows[0]
    current = read_memory(row['address'], row['bytes'])
    need(type(current) is bytes and len(current) == row['bytes'], 'Exact bounded code read required')
    need(digest(current) == row['codeSHA256'], 'Current entry body differs from selected SDK profile')
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--elf', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    need(args.elf.stat().st_size <= MAX_ELF_BYTES, 'ELF file size bound')
    data = args.elf.read_bytes()
    result = inspect_elf(data)
    need(args.elf.read_bytes() == data, 'Read-only input changed during inspection')
    output = json.dumps(result, indent=2) + '\n'
    need(len(output.encode('utf-8')) <= MAX_PROFILE_BYTES, 'Bounded output profile')
    with args.out.open('x', encoding='utf-8', newline='\n') as stream:
        stream.write(output)
    print(json.dumps(dict(profileWritten=True, functions=len(result['functions']),
        missingOptional=len(result['missingOptional']), firmwareChanged=False,
        runtimeHookImplemented=False, abiQualified=False, networkQualified=False)))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
