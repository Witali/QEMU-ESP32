#!/usr/bin/env python3
"""Generate a synthetic 64-KiB LX106 ROM and test explicit ROM reset entry.

No vendor ROM/SDK bytes are included. This checks only the loader/vector,
the established CPU/UART fixture and reset; flash bootstrap is not tested.
"""

import argparse
import json
from pathlib import Path
import struct
import sys

sys.dont_write_bytecode = True
from test_esp8266_bringup import check_guest, digest, fixture, run


def rom_fixture():
    elf = fixture()
    segment = struct.unpack_from("<IIIIIIII", elf, 52)
    code = elf[segment[1]:segment[1] + segment[4]]
    if len(code) > 0x10000 or any(code[0x80:0x83]):
        raise ValueError("Source fixture does not fit the reserved ROM layout")
    rom = bytearray(0x10000)
    rom[:len(code)] = code
    # Xtensa J: target = PC + 4 + sign_extend(imm18).
    # Jump to source code at +100.
    opcode = 6 | ((0x100 - 0x84) << 6)
    rom[0x80:0x83] = opcode.to_bytes(3, "little")
    return bytes(rom)


def check_rom_guest(vm, stream, result):
    check_guest(vm, stream, result, reset_restores_mailbox=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--qemu", type=Path)
    parser.add_argument("--prepare-only", action="store_true")
    args = parser.parse_args()
    if not args.prepare_only and args.qemu is None:
        parser.error("--qemu is required unless --prepare-only is selected")
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    rom = out / "synthetic-rom.bin"
    rom.write_bytes(rom_fixture())
    result = {"kind": "Source-generated ROM loader/reset test; no vendor ROM",
              "romSHA256": digest(rom), "romBytes": rom.stat().st_size,
              "executed": False, "passed": False}
    try:
        if not args.prepare_only:
            result["executed"] = True
            run(args.qemu.resolve(), rom, out, result, checker=check_rom_guest,
                boot_option="-bios")
            result["passed"] = True
    finally:
        (out / "report.json").write_text(json.dumps(result, indent=2) + "\n",
                                         encoding="utf-8")
        print(json.dumps(result))


if __name__ == "__main__":
    main()
