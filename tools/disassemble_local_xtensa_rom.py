#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Save a byte-verified linear listing of an existing, locally supplied ROM.

Nothing is downloaded or executed as guest code. The caller supplies the
chip-specific objdump and official linker symbols. Symbol types are unknown;
linear decoding includes data. This helper does not relicense its inputs.
"""

import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess

ROM_BASE = 0x40000000
MAX_ROM_BYTES = 0x100000


def sha(data):
    return hashlib.sha256(data).hexdigest()


def wrap(rom, symbols):
    names = bytearray(b"\0")
    table = bytearray(16)
    for address, name in symbols:
        offset = len(names)
        names.extend(name.encode("ascii") + b"\0")
        table.extend(struct.pack("<IIIBBH", offset, address, 0, 0x10, 0, 1))
    section_names = b"\0.text\0.symtab\0.strtab\0.shstrtab\0"
    result = bytearray(0x1000)
    result.extend(rom)
    symbol_offset = len(result)
    result.extend(table)
    string_offset = len(result)
    result.extend(names)
    name_offset = len(result)
    result.extend(section_names)
    result.extend(b"\0" * (-len(result) % 4))
    section_offset = len(result)
    sections = [
        (0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
        (1, 1, 6, ROM_BASE, 0x1000, len(rom), 0, 0, 4, 0),
        (7, 2, 0, 0, symbol_offset, len(table), 3, 1, 4, 16),
        (15, 3, 0, 0, string_offset, len(names), 0, 0, 1, 0),
        (23, 3, 0, 0, name_offset, len(section_names), 0, 0, 1, 0),
    ]
    for section in sections:
        result.extend(struct.pack("<10I", *section))
    ident = b"\x7fELF\x01\x01\x01" + b"\0" * 9
    result[:52] = struct.pack("<16sHHIIIIIHHHHHH", ident, 2, 94, 1,
                             ROM_BASE + 0x400, 52, section_offset, 0x300,
                             52, 32, 1, 40, 5, 4)
    result[52:84] = struct.pack("<8I", 1, 0x1000, ROM_BASE, ROM_BASE,
                                len(rom), len(rom), 5, 0x1000)
    return bytes(result)


def verify_rows(rom, text):
    covered = bytearray(len(rom))
    rows = []
    for line in text.splitlines():
        match = re.match(r"^\s*([0-9a-f]{8}):\s+([0-9a-f]+)\s+(.*)$", line)
        if not match:
            continue
        address, raw, operation = match.groups()
        payload = bytes.fromhex(raw)[::-1]
        offset = int(address, 16) - ROM_BASE
        if offset < 0 or offset + len(payload) > len(rom):
            raise ValueError("Disassembly row outside ROM")
        if rom[offset:offset + len(payload)] != payload:
            raise ValueError("Disassembly bytes differ at " + address)
        if any(covered[offset:offset + len(payload)]):
            raise ValueError("Overlapping disassembly row")
        covered[offset:offset + len(payload)] = b"\1" * len(payload)
        rows.append((int(address, 16), line.rstrip(), operation))
    if not all(covered):
        raise ValueError("Listing does not cover every supplied ROM byte")
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("rom", "symbols", "objdump", "out"):
        parser.add_argument("--" + option, type=Path, required=True)
    parser.add_argument("--chip", choices=("esp32", "esp32s3"), required=True)
    parser.add_argument("--annotations", type=Path,
                        help="Optional reviewed address/encoding/comment JSON")
    args = parser.parse_args()
    rom = args.rom.read_bytes()
    symbols_raw = args.symbols.read_bytes()
    tool_raw = args.objdump.read_bytes()
    if not 0 < len(rom) <= MAX_ROM_BYTES:
        raise ValueError("Unexpected ROM size")
    parsed = re.findall(r"\b([A-Za-z_]\w*)\s*=\s*(0x[0-9a-fA-F]+)\s*[;)]",
                        symbols_raw.decode("utf-8"))
    symbols = sorted({(int(value, 16), name) for name, value in parsed
                      if ROM_BASE <= int(value, 16) < ROM_BASE + len(rom)})
    if not symbols:
        raise ValueError("No ROM-range linker symbols")
    # S3 exports short literal-load/jump veneers. Give their independently
    # bounded targets a decoding boundary as well; these are derived aliases,
    # not extra official function names or an inferred ABI.
    derived = []
    for address, name in symbols:
        offset = address - ROM_BASE
        if (name.startswith("rom_pbus_") and offset >= 4
                and rom[offset:offset + 6] == b"\x91\xff\xff\xa0\x09\x00"):
            target, = struct.unpack_from("<I", rom, offset - 4)
            if not ROM_BASE <= target < ROM_BASE + len(rom):
                raise ValueError("PBUS veneer target outside ROM")
            derived.append((target, name + "__literal_jump_target"))
    symbols = sorted(set(symbols + derived))
    args.out.mkdir()  # Never overwrite a previous case.
    elf = args.out / "container.elf"
    elf.write_bytes(wrap(rom, symbols))
    version = subprocess.run([str(args.objdump), "--version"], check=True,
                             capture_output=True, timeout=15).stdout.decode()
    completed = subprocess.run([str(args.objdump), "-d", "-z", "-w", str(elf)],
                               capture_output=True, check=True, timeout=60)
    (args.out / "objdump.stderr").write_bytes(completed.stderr)
    rows = verify_rows(rom, completed.stdout.decode("utf-8"))
    notes_raw = args.annotations.read_bytes() if args.annotations else b"{}"
    notes = json.loads(notes_raw)
    reviewed = notes.get("instructions", {})
    if reviewed and notes.get("romSHA256") != sha(rom):
        raise ValueError("Reviewed comments belong to another ROM")
    seen = set()
    by_address = {}
    for address, name in symbols:
        by_address.setdefault(address, []).append(name)
    heading = [
        "; " + args.chip.upper() + " retained ROM: byte-verified linear listing",
        "; ROM file " + args.rom.name + "; SHA256 " + sha(rom),
        "; Symbol table " + args.symbols.name + "; SHA256 " + sha(symbols_raw),
        "; " + version.splitlines()[0],
        "; Not reconstructed C source. Symbol types and most bodies are unreviewed.",
        "; Linear decoding includes literal pools, strings and other data.",
        "; Every supplied byte is represented, including zero runs and any tail.",
        "; ROM license/provenance stays separate from this GPL helper.",
        "; See docs/ROM_COMPARISON.md for mappings, reviewed subsets and limits.",
        "",
    ]
    listing = list(heading)
    for address, line, operation in rows:
        if address in by_address:
            listing.extend(["", "; SYMBOL " + ", ".join(by_address[address]),
                            "; Linker name or explicitly suffixed literal-jump alias; body not automatically reviewed."])
        key = f"{address:08x}"
        if key in reviewed:
            note = reviewed[key]
            encoded = line.split(":", 1)[1].split()[0]
            if encoded != note["encoding"]:
                raise ValueError("Reviewed instruction encoding changed at " + key)
            seen.add(key)
            listing.append("; REVIEWED " + note["comment"])
        listing.append(line)
    if seen != set(reviewed):
        raise ValueError("Reviewed instruction boundary absent from listing")
    listing_bytes = ("\n".join(listing) + "\n").encode()
    (args.out / "listing.txt").write_bytes(listing_bytes)
    if (args.rom.read_bytes() != rom or args.symbols.read_bytes() != symbols_raw
            or args.objdump.read_bytes() != tool_raw):
        raise RuntimeError("Input changed during disassembly")
    report = {"romFile": args.rom.name, "romSHA256": sha(rom),
              "bytesVerified": len(rom), "base": hex(ROM_BASE),
              "symbolTable": args.symbols.name, "symbolsSHA256": sha(symbols_raw),
              "symbolCount": len(symbols), "objdumpSHA256": sha(tool_raw),
              "derivedPbusJumpAliases": len(derived),
              "reviewedInstructions": len(reviewed),
              "annotationsSHA256": sha(notes_raw) if args.annotations else None,
              "objdumpVersion": version.splitlines()[0],
              "listingSHA256": sha(listing_bytes), "guestExecuted": False,
              "allFunctionsReviewed": False}
    (args.out / "report.json").write_text(json.dumps(report, indent=2) + "\n",
                                          encoding="utf-8", newline="\n")
    print(json.dumps(report))


if __name__ == "__main__":
    main()
