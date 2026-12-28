#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Exercise real LX106 execution before/after SPI programming and cache flush.

Original vendor-free test code only; this is not SDK Hello World acceptance.
The only writable image is generated in a fresh case output directory.
Execution requires a separately frozen candidate and outer process owner.
"""

import argparse
import hashlib
import json
from pathlib import Path
import socket
import struct
import sys
import time
import uuid

sys.dont_write_bytecode = True
from test_esp32_clock_stall import qmp
from test_esp32_idf6_compat import StoppedQTest, need

IRAM, DRAM = 0x40100000, 0x3ffe8000
DONE = 0x8266f1a5
OLD_CODE = bytes.fromhex("0c720df0")  # MOVI.N a2,7; RET.N
NEW_CODE = bytes.fromhex("0c320df0")  # MOVI.N a2,3; RET.N (only one NOR bit clears)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fixture():
    code = bytearray(0x100)
    pool = 0

    def emit(opcode):
        code.extend(opcode.to_bytes(3, "little"))

    def literal(reg, value):
        nonlocal pool
        need(pool < 0x100, "Literal pool overflow")
        struct.pack_into("<I", code, pool, value)
        offset = (pool - ((len(code) + 3) & ~3)) // 4
        emit(1 | reg << 4 | (offset & 0xffff) << 8)  # L32R
        pool += 4

    def store(reg, base, word):
        emit(0x6002 | reg << 4 | base << 8 | word << 16)  # S32I

    def load(reg, base, word):
        emit(0x2002 | reg << 4 | base << 8 | word << 16)  # L32I

    literal(12, DRAM)
    literal(13, 0x3ff0000c)
    literal(14, 0x60000200)
    literal(15, 0x60000000)
    literal(3, (1 << 17) | (1 << 13))  # SPI AHB/FASTRD configuration
    store(3, 14, 2)
    literal(3, 1 << 8)
    store(3, 13, 0)
    literal(8, 0x40201000)
    emit(0x0008c0)  # CALLX0 a8; returned value is in a2.
    store(2, 12, 1)
    literal(3, 1 << 30)
    store(3, 14, 0)  # WREN
    literal(3, int.from_bytes(NEW_CODE, "little"))
    store(3, 14, 16)
    literal(3, (4 << 24) | 0x1000)
    store(3, 14, 1)
    literal(3, 1 << 25)
    store(3, 14, 0)  # PP
    emit(0x0008c0)
    store(2, 12, 2)  # Cached old instruction view still returns 7.
    literal(3, (1 << 8) | 1)
    store(3, 13, 0)  # Real guest cache flush; no host patch/reset/hook.
    emit(0x0008c0)
    store(2, 12, 3)  # Refreshed code must return 3, not a stale TCG TB.
    load(4, 8, 0)
    store(4, 12, 4)
    literal(3, 1 << 27)
    store(3, 14, 0)
    load(4, 14, 4)
    store(4, 12, 5)
    load(4, 13, 0)
    store(4, 12, 6)
    literal(3, ord("W"))
    store(3, 15, 0)
    literal(3, DONE)
    store(3, 12, 0)
    emit(0xffff06)  # J .
    code_offset = 0x100
    data_offset = (code_offset + len(code) + 15) & ~15
    image = bytearray(data_offset + 64)
    struct.pack_into("<16sHHIIIIIHHHHHH", image, 0,
                     b"\x7fELF\x01\x01\x01" + bytes(9), 2, 94, 1,
                     IRAM + 0x100, 52, 0, 0, 52, 32, 2, 0, 0, 0)
    struct.pack_into("<IIIIIIII", image, 52, 1, code_offset, IRAM, IRAM,
                     len(code), len(code), 5, 4)
    struct.pack_into("<IIIIIIII", image, 84, 1, data_offset, DRAM, DRAM,
                     64, 64, 6, 4)
    image[code_offset:code_offset + len(code)] = code
    return bytes(image)


def run(qemu, elf, flash, out, result):
    uart = out / "uart.bin"
    name = "esp8266-flash-" + uuid.uuid4().hex
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(4)
        argv = [str(qemu), "-name", name, "-machine", "esp8266,flash-writable=on",
                "-kernel", str(elf), "-drive", "if=mtd,format=raw,file=" + flash.as_posix(),
                "-accel", "tcg,thread=single", "-icount", "shift=3,sleep=on",
                "-S", "-nic", "none", "-display", "none", "-monitor", "none",
                "-chardev", "file,id=uart0,path=" + uart.as_posix(),
                "-serial", "chardev:uart0", "-serial", "none", "-qtest", "stdio",
                "-qtest-log", "none", "-qmp", "tcp:127.0.0.1:" + str(listener.getsockname()[1])]
        result["argv"] = argv
        vm = StoppedQTest(argv, out)
        vm.deadline = time.monotonic() + 15
        quit_ok = False
        try:
            need(vm.read(DRAM) == 0, "Mailbox not initialized")
            conn, _ = listener.accept()
            with conn, conn.makefile("rwb") as stream:
                conn.settimeout(3)
                need("QMP" in json.loads(stream.readline(65536)), "QMP greeting")
                qmp(stream, "qmp_capabilities")
                need(qmp(stream, "query-name")["name"] == name, "QMP owner")
                qmp(stream, "cont")
                deadline = time.monotonic() + 2
                while vm.read(DRAM) != DONE and time.monotonic() < deadline:
                    time.sleep(0.005)
                qmp(stream, "stop")
                need(not qmp(stream, "query-status")["running"], "Guest stop")
                words = [vm.read(DRAM + i * 4) for i in range(7)]
                result["mailbox"] = words
                need(words[0] == DONE, "Guest completion missing")
                need(words[1:4] == [7, 7, 3], "Flash instruction/cache/TCG coherence")
                need(words[4] == int.from_bytes(NEW_CODE, "little"), "Flash data view")
                need(not words[5] & 3, "NOR WEL/WIP after program")
                need(words[6] & 3 == 3, "Cache flush acknowledgement")
                qmp(stream, "quit")
                quit_ok = vm.proc.wait(timeout=3) == 0
        finally:
            vm.close(expected_exit=quit_ok)
            result.update(exitCode=vm.proc.returncode, qmpQuit=quit_ok,
                          eof=vm.eof.is_set(), controllerErrors=len(vm.errors))
        need(quit_ok and not vm.errors and vm.eof.is_set(), "Guest collection")
    need(uart.read_bytes() == b"W", "Guest UART marker")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--prepare-only", action="store_true")
    parser.add_argument("--qemu", type=Path)
    args = parser.parse_args()
    if not args.prepare_only and args.qemu is None:
        parser.error("--qemu is required unless --prepare-only is selected")
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    elf, flash = out / "synthetic.elf", out / "writable-flash.bin"
    elf.write_bytes(fixture())
    image = bytearray(b"\xff" * 0x100000)
    image[0x1000:0x1004] = OLD_CODE
    flash.write_bytes(image)
    pins = {str(path): digest(path) for path in [
        Path(__file__), elf, Path(__file__).with_name("test_esp32_clock_stall.py"),
        Path(__file__).with_name("test_esp32_idf6_compat.py")]}
    if args.qemu:
        pins[str(args.qemu.resolve())] = digest(args.qemu)
    result = {"passed": False, "executed": False, "sdkBootPassed": False,
              "flashSHA256Before": digest(flash), "inputSHA256": pins}
    try:
        if not args.prepare_only:
            result["executed"] = True
            run(args.qemu.resolve(), elf, flash, out, result)
            image[0x1000:0x1004] = NEW_CODE
            need(flash.read_bytes() == image, "Exact persistent NOR image")
        result["passed"] = True
    except Exception as exc:
        result["failure"] = type(exc).__name__ + ": " + str(exc)
    finally:
        result["inputPinsUnchanged"] = all(digest(Path(p)) == h for p, h in pins.items())
        result["passed"] &= result["inputPinsUnchanged"]
        result["flashSHA256After"] = digest(flash)
        (out / "report.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result))
    return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
