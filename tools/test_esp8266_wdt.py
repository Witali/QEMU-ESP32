#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Exercise real LX106 watchdog IRQ8 delivery, acknowledgement and RFE.

Original vendor-free fixture only, not SDK Hello World acceptance.
Execution requires a separately frozen candidate and finite process owner.
"""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
import time

sys.dont_write_bytecode = True
from test_esp32_clock_stall import qmp
from test_esp32_idf6_compat import need
from test_esp8266_bringup import run


IRAM, DRAM = 0x40100000, 0x3ffe8000
DONE, HANDLED = 0x8266d008, 0x82660808


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fixture():
    """Encode base instructions from the existing LX106 ISA tables."""
    code = bytearray(0x600)
    pc, pool = 0x100, 0

    def emit(opcode):
        nonlocal pc
        code[pc:pc + 3] = opcode.to_bytes(3, "little")
        pc += 3

    def literal(reg, value):
        nonlocal pool
        need(pool < (0x100 if pc < 0x400 else 0x440), "Literal pool overflow")
        struct.pack_into("<I", code, pool, value)
        offset = (pool - ((pc + 3) & ~3)) // 4
        emit(1 | reg << 4 | (offset & 0xffff) << 8)
        pool += 4

    def store(reg, base, word):
        emit(0x6002 | reg << 4 | base << 8 | word << 16)

    def sample(sreg, word):
        emit(0x030000 | sreg << 8 | 4 << 4)
        store(4, 12, word)

    def wsr(sreg, reg):
        emit(0x130000 | sreg << 8 | reg << 4)

    literal(12, DRAM)
    literal(13, 0x3ff00004)
    literal(14, 0x60000900)
    literal(15, 0x60000000)
    literal(3, IRAM + 0x400)
    wsr(231, 3)  # VECBASE: user exception vector at +0x50.
    literal(3, 1 << 8)
    wsr(228, 3)  # INTENABLE: only watchdog IRQ8.
    literal(3, 0x20)
    wsr(230, 3)  # PS.UM=1, EXCM=0, INTLEVEL=0.
    emit(0x002000)  # ISYNC
    literal(3, 1)
    store(3, 13, 0)  # DPORT watchdog edge gate.
    literal(3, 0)
    store(3, 14, 1)  # First interval: 0.8 ms.
    literal(3, 11)
    store(3, 14, 2)  # Second interval: 1.6384 s, ample handler margin.
    literal(3, 0x39)
    store(3, 14, 0)
    literal(3, 0x73)
    store(3, 14, 5)
    emit(0x007000)  # WAITI0; real watchdog event must wake the CPU.
    resume_pc = IRAM + pc
    literal(3, 0x38)
    store(3, 14, 0)  # Disable after returning from the handler.
    sample(226, 5)
    sample(230, 6)
    sample(234, 7)
    literal(3, ord("D"))
    store(3, 15, 0)
    literal(3, DONE)
    store(3, 12, 0)
    emit(0xffff06)

    pc, pool = 0x450, 0x400
    literal(12, DRAM)
    literal(14, 0x60000900)
    sample(226, 1)  # IRQ8 is pending in the actual exception handler.
    sample(232, 2)  # EXCCAUSE=4: level1 interrupt.
    sample(177, 3)  # EPC1: instruction after WAITI.
    literal(3, 0x73)
    store(3, 14, 5)  # Feed deasserts the source; clear CPU's edge latch too.
    literal(3, 1 << 8)
    wsr(227, 3)  # INTCLEAR
    literal(3, HANDLED)
    store(3, 12, 4)
    emit(0x003000)  # RFE: main must execute after the exception.
    need(pc <= len(code), "Handler overlaps image bounds")

    image = bytearray(0x100 + len(code) + 64)
    struct.pack_into("<16sHHIIIIIHHHHHH", image, 0,
                     b"\x7fELF\x01\x01\x01" + bytes(9), 2, 94, 1,
                     IRAM + 0x100, 52, 0, 0, 52, 32, 2, 0, 0, 0)
    struct.pack_into("<IIIIIIII", image, 52, 1, 0x100, IRAM, IRAM,
                     len(code), len(code), 5, 4)
    struct.pack_into("<IIIIIIII", image, 84, 1, 0x100 + len(code), DRAM, DRAM,
                     64, 64, 6, 4)
    image[0x100:0x100 + len(code)] = code
    return bytes(image), resume_pc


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
    elf = out / "watchdog.elf"
    image, resume_pc = fixture()
    elf.write_bytes(image)
    helpers = [Path(__file__).with_name(n) for n in [
        "test_esp32_clock_stall.py", "test_esp32_idf6_compat.py",
        "test_esp8266_bringup.py"]]
    pins = {str(p): digest(p) for p in [Path(__file__), elf, *helpers]}
    if args.qemu:
        pins[str(args.qemu.resolve())] = digest(args.qemu)
    result = {"passed": False, "executed": False, "sdkBootPassed": False,
              "inputSHA256": pins, "expectedResumePC": resume_pc}

    def check_guest(vm, stream, report):
        qmp(stream, "cont")
        deadline = time.monotonic() + 2
        while vm.read(DRAM) != DONE and time.monotonic() < deadline:
            time.sleep(0.005)
        qmp(stream, "stop")
        words = [vm.read(DRAM + i * 4) for i in range(8)]
        report["mailbox"] = words
        need(words[0] == DONE and words[4] == HANDLED,
             "Guest IRQ/return markers")
        need(words[1] & (1 << 8) and words[2] == 4, "Actual IRQ8 exception")
        need(words[3] == resume_pc, "Interrupt return address")
        need(not words[5] & (1 << 8), "IRQ8 source/edge acknowledgement")
        need(words[6] == 0x20 and words[7] > 0, "RFE restored execution state")

    try:
        if not args.prepare_only:
            result["executed"] = True
            run(args.qemu.resolve(), elf, out, result, checker=check_guest,
                expected_uart=b"D")
        result["passed"] = True
    except Exception as exc:
        result["failure"] = type(exc).__name__ + ": " + str(exc)
    finally:
        result["inputPinsUnchanged"] = all(digest(Path(p)) == d
                                           for p, d in pins.items())
        result["passed"] &= result["inputPinsUnchanged"]
        (out / "report.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result))
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
