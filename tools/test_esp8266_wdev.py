#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Exercise actual LX106 TSF0 NMI entry, W1C and RFI3 in a vendor-free ELF.

--prepare-only emits test data and is not a passing runtime result.
Execution requires a separately frozen candidate and finite process owner.
This is not SDK Hello World, RF, radio or other-chip acceptance.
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
DONE, HANDLED = 0x8266d014, 0x82661414
EVENT = 1 << 27
RUN = 1 << 31


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fixture():
    """Use existing LX106 ISA encodings; no compiler or CPU interpreter."""
    code = bytearray(0x600)
    pc, pool = 0x100, 0

    def emit(opcode):
        nonlocal pc
        code[pc:pc + 3] = opcode.to_bytes(3, "little")
        pc += 3

    def literal(reg, value):
        nonlocal pool
        limit = 0x100 if pc < 0x400 else 0x420
        need(pool + 4 <= limit, "Literal pool overlaps executable code")
        struct.pack_into("<I", code, pool, value)
        offset = (pool - ((pc + 3) & ~3)) // 4
        emit(1 | reg << 4 | (offset & 0xffff) << 8)
        pool += 4

    def store(reg, base, word):
        emit(0x6002 | reg << 4 | base << 8 | word << 16)

    def load(reg, base, word):
        emit(0x2002 | reg << 4 | base << 8 | word << 16)

    def sample(sreg, word):
        emit(0x030000 | sreg << 8 | 4 << 4)
        store(4, 12, word)

    def wsr(sreg, reg):
        emit(0x130000 | sreg << 8 | reg << 4)

    literal(12, DRAM)
    literal(13, 0x3ff21000)
    literal(14, 0x3ff00000)
    literal(15, 0x3ff20c00)
    literal(11, 0x60000000)
    literal(3, IRAM + 0x400)
    wsr(231, 3)  # VECBASE: actual NMI vector offset is +0x20.
    literal(3, 0)
    wsr(228, 3)  # INTENABLE=0; NMI must not depend on this mask.
    literal(3, 0x2f)
    wsr(230, 3)  # PS.UM=1, EXCM=0, INTLEVEL=15.
    emit(0x002000)  # ISYNC
    literal(3, 1)
    store(3, 14, 0)  # DPORT global NMI gate.
    literal(3, EVENT)
    store(3, 15, 6)  # Existing WDEV event-enable mask.
    literal(3, RUN)
    store(3, 13, 5)  # TSF update enable.
    literal(3, 0)
    store(3, 13, 6)  # Same timestamp order as the SDK watchdog.
    store(3, 13, 7)
    store(3, 13, 6)
    store(3, 13, 40)  # Target high.
    literal(3, 100)
    store(3, 13, 39)  # Target low: 100 us.
    literal(3, RUN)
    store(3, 13, 38)
    # ISA table: WAITI base0x7000, operand s occupies bits11:8.
    emit(0x007000 | 15 << 8)  # WAITI15 keeps maskable IRQs blocked.
    resume_pc = IRAM + pc
    sample(230, 7)
    sample(228, 8)
    load(4, 13, 1)
    store(4, 12, 9)
    literal(3, ord("N"))
    store(3, 11, 0)
    literal(3, DONE)
    store(3, 12, 0)
    emit(0xffff06)
    need(pc < 0x400, "Main code overlaps vector literals")

    pc, pool = 0x420, 0x400
    literal(12, DRAM)
    literal(15, 0x3ff20c00)
    sample(179, 1)  # EPC3: instruction following WAITI15.
    sample(195, 2)  # EPS3: saved PS with INTLEVEL15.
    sample(230, 3)  # Active NMI level3.
    load(4, 15, 8)
    store(4, 12, 4)  # Actual TSF0 pending source, independent of INTENABLE.
    literal(3, EVENT)
    store(3, 15, 9)  # W1C; no CPU interrupt clearing or guest-function bypass.
    load(4, 15, 8)
    store(4, 12, 5)
    literal(3, HANDLED)
    store(3, 12, 6)
    # ISA table: RFI base0x3010, operand s occupies bits11:8.
    emit(0x003010 | 3 << 8)
    need(pc <= len(code), "NMI handler exceeds code segment")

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
    image, resume_pc = fixture()
    elf = out / "wdev-nmi.elf"
    elf.write_bytes(image)
    helpers = [Path(__file__).with_name(n) for n in [
        "test_esp32_clock_stall.py", "test_esp32_idf6_compat.py",
        "test_esp8266_bringup.py"]]
    pins = {str(p): digest(p) for p in [Path(__file__), elf, *helpers]}
    if args.qemu:
        pins[str(args.qemu.resolve())] = digest(args.qemu)
    result = {"passed": False, "prepared": True, "executed": False,
              "sdkBootPassed": False, "prepareOnly": args.prepare_only,
              "inputSHA256": pins, "expectedResumePC": resume_pc}

    def check_guest(vm, stream, report):
        qmp(stream, "cont")
        deadline = time.monotonic() + 2
        while vm.read(DRAM) != DONE and time.monotonic() < deadline:
            time.sleep(0.005)
        qmp(stream, "stop")
        words = [vm.read(DRAM + i * 4) for i in range(10)]
        report["mailbox"] = words
        need(words[0] == DONE and words[6] == HANDLED, "NMI and return markers")
        need(words[1] == resume_pc and words[2] == 0x2f, "EPC3/EPS3 saved state")
        need(words[3] & 15 == 3, "Actual NMI vector level")
        need(words[4] == EVENT and words[5] == 0, "Actual TSF0 source and W1C")
        need(words[7] == 0x2f and words[8] == 0, "RFI3 restored masked state")
        need(words[9] >= 100, "Timer elapsed before NMI delivery")

    try:
        if not args.prepare_only:
            result["executed"] = True
            run(args.qemu.resolve(), elf, out, result, checker=check_guest,
                expected_uart=b"N")
            result["passed"] = True
    except Exception as exc:
        result["failure"] = type(exc).__name__ + ": " + str(exc)
    finally:
        result["inputPinsUnchanged"] = all(digest(Path(p)) == d
                                           for p, d in pins.items())
        result["passed"] &= result["inputPinsUnchanged"]
        (out / "report.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result))
    return 0 if (result["inputPinsUnchanged"] and
                 (args.prepare_only or result["passed"])) else 1


if __name__ == "__main__":
    raise SystemExit(main())
