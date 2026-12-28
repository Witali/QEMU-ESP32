#!/usr/bin/env python3
"""Wrap a locally supplied ESP8266 ROM in ELF for offline symbol inspection.

This tool contains no ROM bytes and does not download or execute firmware.
Symbol names and addresses come from the supplied linker script; their types
and implementation behavior are deliberately not inferred.
"""

import argparse
import hashlib
import json
from pathlib import Path
import re
import struct


ROM_BASE = 0x40000000
ROM_SIZE = 0x10000


def wrap_rom(rom, symbol_text):
    if len(rom) != ROM_SIZE:
        raise ValueError("ESP8266 ROM input must contain exactly 65536 bytes")
    symbols = re.findall(
        r"PROVIDE\s*\(\s*([A-Za-z_][A-Za-z_0-9]*)\s*=\s*"
        r"(0x[0-9a-fA-F]+)\s*\)\s*;", symbol_text)
    if not symbols:
        raise ValueError("No PROVIDE symbols found in the linker script")

    names = bytearray(b"\0")
    symtab = bytearray(16)  # ELF symbol zero.
    seen = set()
    rom_symbols = 0
    for name, value in symbols:
        if name in seen:
            raise ValueError("Duplicate linker symbol: " + name)
        seen.add(name)
        address = int(value, 16)
        in_rom = ROM_BASE <= address < ROM_BASE + ROM_SIZE
        rom_symbols += in_rom
        offset = len(names)
        names.extend(name.encode("ascii") + b"\0")
        # STB_GLOBAL/STT_NOTYPE: the linker table has no function/data types.
        symtab.extend(struct.pack("<IIIBBH", offset, address, 0, 0x10, 0,
                                  1 if in_rom else 0xfff1))

    section_names = b"\0.text\0.symtab\0.strtab\0.shstrtab\0"
    text_offset = 0x1000
    result = bytearray(text_offset)
    result.extend(rom)
    sym_offset = len(result)
    result.extend(symtab)
    str_offset = len(result)
    result.extend(names)
    shstr_offset = len(result)
    result.extend(section_names)
    result.extend(b"\0" * (-len(result) % 4))
    section_offset = len(result)
    sections = [
        (0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
        (1, 1, 6, ROM_BASE, text_offset, ROM_SIZE, 0, 0, 4, 0),
        (7, 2, 0, 0, sym_offset, len(symtab), 3, 1, 4, 16),
        (15, 3, 0, 0, str_offset, len(names), 0, 0, 1, 0),
        (23, 3, 0, 0, shstr_offset, len(section_names), 0, 0, 1, 0),
    ]
    for section in sections:
        result.extend(struct.pack("<IIIIIIIIII", *section))

    ident = b"\x7fELF\x01\x01\x01" + b"\0" * 9
    header = struct.pack("<16sHHIIIIIHHHHHH", ident, 2, 94, 1,
                         ROM_BASE + 0x80, 52, section_offset, 0x300,
                         52, 32, 1, 40, len(sections), 4)
    result[:52] = header
    result[52:84] = struct.pack("<IIIIIIII", 1, text_offset, ROM_BASE,
                                ROM_BASE, ROM_SIZE, ROM_SIZE, 5, 0x1000)
    return bytes(result), {"symbolCount": len(symbols),
                           "symbolsInRomRange": rom_symbols,
                           "romBytes": len(rom), "romBase": hex(ROM_BASE),
                           "entry": hex(ROM_BASE + 0x80)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", type=Path, required=True)
    parser.add_argument("--symbols", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    rom = args.rom.read_bytes()
    symbols = args.symbols.read_bytes()
    elf, report = wrap_rom(rom, symbols.decode("ascii"))
    # Never overwrite a previous research artifact or supplied input.
    with args.out.open("xb") as stream:
        stream.write(elf)
    report.update(romSHA256=hashlib.sha256(rom).hexdigest(),
                  symbolTableSHA256=hashlib.sha256(symbols).hexdigest(),
                  elfSHA256=hashlib.sha256(elf).hexdigest(),
                  executed=False)
    print(json.dumps(report))


if __name__ == "__main__":
    main()
