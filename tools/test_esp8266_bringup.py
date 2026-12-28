#!/usr/bin/env python3
"""Generate and optionally run a ROM/SDK-free LX106 bring-up ELF.

--prepare-only generates source-derived test data and never launches QEMU.
Execution requires a separately coordinated candidate and outer process owner.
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

IRAM, DRAM, UART = 0x40100000, 0x3FFE8000, 0x60000000
DONE = 0x8266C0DE
HERE = Path(__file__).resolve()


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fixture():
    """Encode only base LX106 instructions from its local ISA tables."""
    code = bytearray(0x100)
    pool = 0

    def emit(opcode):
        code.extend(opcode.to_bytes(3, "little"))

    def literal(reg, value):
        nonlocal pool
        need(pool < 0x100, "Literal pool overflow")
        struct.pack_into("<I", code, pool, value)
        offset = (pool - ((len(code) + 3) & ~3)) // 4
        emit(1 | reg << 4 | (offset & 0xFFFF) << 8)  # L32R
        pool += 4

    def store(reg, base, word):
        emit(0x6002 | reg << 4 | base << 8 | word << 16)  # S32I

    def sample(sreg, word):
        emit(0x030000 | sreg << 8 | 7 << 4)  # RSR a7, sreg
        store(7, 2, word)

    literal(2, DRAM)
    literal(3, UART)
    literal(4, 0)
    literal(5, 256)
    literal(6, ord("Z"))
    literal(8, DONE)
    emit(0x13EA00 | 4 << 4)  # WSR a4, CCOUNT
    emit(0x13F000 | 5 << 4)  # WSR a5, CCOMPARE0
    sample(226, 1)  # INTERRUPT before compare
    sample(234, 2)  # CCOUNT before fixed work
    code.extend(b"\xf0\x20\x00" * 512)  # NOP
    sample(226, 3)
    sample(234, 4)
    emit(0x13F000 | 5 << 4)  # Rewrite acknowledges pending compare IRQ.
    sample(226, 5)
    store(4, 3, 9)  # CONF1: zero RX threshold
    literal(7, 0x401C)  # 8N1 and loopback
    store(7, 3, 8)
    literal(7, 1)
    store(7, 3, 3)  # RX full interrupt enable
    store(6, 3, 0)
    sample(226, 6)
    emit(0x2002 | 7 << 4 | 3 << 8)  # L32I a7, a3, 0: drain RX
    store(7, 2, 7)
    literal(7, 0x1FF)
    store(7, 3, 4)  # W1C
    sample(226, 8)
    literal(7, 0x1C)
    store(7, 3, 8)  # Leave loopback, emit one real console marker.
    store(6, 3, 0)
    store(8, 2, 0)
    emit(0xFFFF06)  # J .

    # ELF32 LE, EM_XTENSA, two PT_LOAD segments: IRAM and zeroed mailbox.
    code_offset = 0x100
    data_offset = (code_offset + len(code) + 15) & ~15
    image = bytearray(data_offset + 64)
    ident = b"\x7fELF\x01\x01\x01" + bytes(9)
    struct.pack_into("<16sHHIIIIIHHHHHH", image, 0, ident, 2, 94, 1,
                     IRAM + 0x100, 52, 0, 0, 52, 32, 2, 0, 0, 0)
    struct.pack_into("<IIIIIIII", image, 52, 1, code_offset, IRAM, IRAM,
                     len(code), len(code), 5, 4)
    struct.pack_into("<IIIIIIII", image, 84, 1, data_offset, DRAM, DRAM,
                     64, 64, 6, 4)
    image[code_offset:code_offset + len(code)] = code
    return bytes(image)


def check_guest(vm, stream, result, reset_restores_mailbox=True):
    result["passes"] = []
    result["reset_restores_elf_mailbox"] = reset_restores_mailbox
    for iteration in range(2):
        if not reset_restores_mailbox:
            if iteration:
                need(vm.read(DRAM) == DONE, "ROM reset must retain SRAM")
            # A host-controlled completion watchpoint, not a ROM service hook.
            vm.write(DRAM, 0)
        need(vm.read(DRAM) == 0, "Mailbox not restored before boot")
        qmp(stream, "cont")
        deadline = time.monotonic() + 2
        while vm.read(DRAM) != DONE and time.monotonic() < deadline:
            time.sleep(0.005)
        qmp(stream, "stop")
        need(not qmp(stream, "query-status")["running"], "Guest stop failed")
        words = [vm.read(DRAM + 4 * i) for i in range(9)]
        need(words[0] == DONE, "Guest marker missing")
        need(not words[1] & 64 and words[3] & 64, "CPU compare pending IRQ")
        need(not words[5] & 64, "CPU compare acknowledgement")
        need(315 <= words[4] - words[2] <= 350, "80 MHz CCOUNT slope")
        need(words[6] & 32 and not words[8] & 32, "UART CPU IRQ5 and clear")
        need(words[7] == ord("Z"), "Guest loopback data")
        result["passes"].append(words)
        if iteration == 0:
            qmp(stream, "system_reset")
            deadline = time.monotonic() + 2
            while (reset_restores_mailbox and vm.read(DRAM) != 0
                   and time.monotonic() < deadline):
                time.sleep(0.005)
    need(len(result["passes"]) == 2, "Reset pass missing")


def run(qemu, elf, out, result, checker=check_guest, expected_uart=b"ZZ",
        boot_option="-kernel"):
    need(boot_option in ("-kernel", "-bios"), "Unsupported test boot option")
    folder = out / "tcg"
    folder.mkdir()
    uart_log = folder / "uart.bin"
    name = "esp8266-bringup-" + uuid.uuid4().hex
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(4)
        command = [str(qemu), "-name", name, "-machine", "esp8266",
                   boot_option, str(elf), "-accel", "tcg,thread=single",
                   "-icount", "shift=3,sleep=on", "-S", "-nic", "none",
                   "-display", "none", "-monitor", "none",
                   "-chardev", f"file,id=uart0,path={uart_log.as_posix()}",
                   "-serial", "chardev:uart0", "-serial", "none",
                   "-qtest", "stdio", "-qtest-log", "none",
                   "-qmp", "tcp:127.0.0.1:" + str(listener.getsockname()[1])]
        result["argv"] = command
        vm = StoppedQTest(command, folder)
        vm.deadline = time.monotonic() + 15
        quit_ok = False
        try:
            vm.read(DRAM)
            conn, _ = listener.accept()
            with conn, conn.makefile("rwb") as stream:
                conn.settimeout(3)
                need("QMP" in json.loads(stream.readline(65536)), "QMP greeting")
                qmp(stream, "qmp_capabilities")
                need(qmp(stream, "query-name")["name"] == name, "QMP owner")
                checker(vm, stream, result)
                qmp(stream, "quit")
                quit_ok = vm.proc.wait(timeout=3) == 0
        finally:
            vm.close(expected_exit=quit_ok)
            result.update(exit_code=vm.proc.returncode, qmp_quit=quit_ok,
                          eof=vm.eof.is_set(), controller_errors=len(vm.errors))
        need(quit_ok and not vm.errors and vm.eof.is_set(), "Guest collection")
        need(uart_log.read_bytes() == expected_uart, "Console markers across reset")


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
    elf = out / "synthetic.elf"
    elf.write_bytes(fixture())
    inputs = {"fixture": HERE, "elf": elf,
              "qtest_helper": HERE.with_name("test_esp32_idf6_compat.py"),
              "qmp_helper": HERE.with_name("test_esp32_clock_stall.py")}
    if not args.prepare_only:
        inputs["qemu"] = args.qemu.resolve(strict=True)
    pins = {key: digest(path) for key, path in inputs.items()}
    report = {"passed": False, "executed": False, "sha256": pins}
    try:
        if not args.prepare_only:
            report["executed"] = True
            run(inputs["qemu"], elf, out, report)
        report["passed"] = True
    except Exception as exc:
        report["failure"] = type(exc).__name__
        if type(exc) is RuntimeError and len(str(exc)) < 80:
            report["reason"] = str(exc)
    finally:
        report["unchanged"] = pins == {key: digest(path) for key, path in inputs.items()}
        report["passed"] &= report["unchanged"]
        (out / "report.json").write_text(json.dumps(report, indent=2) + "\n",
                                         encoding="utf-8")
    print(json.dumps(report, indent=2))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
