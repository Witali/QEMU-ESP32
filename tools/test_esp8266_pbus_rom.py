#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Execute retained ROM PBUS functions from a bounded synthetic component ELF.

This is not SDK boot or radio qualification. --prepare-only starts no guest.
No ROM bytes are included here; the caller supplies the already-local image.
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

sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_esp32_clock_stall import qmp
from test_esp32_idf6_compat import StoppedQTest, need

ROM, IRAM, DRAM, TABLE = 0x40000000, 0x40100000, 0x3ffe8000, 0x3fffcce0
ROM_SHA = "32f199bf10da9a08c6c4e1b556b29c7606656b8a6d04e4f17d5afa74e5d98c68"
DONE = 0x8266b053
SELECTORS = bytes([0, 2, 4, 5, 7, 9, 11, 12])
EXPECTED = [DONE, 0x81, 0x5029, 0x1c000000, 0x55, 0x81,
            0x1ff, 0x1ff, 0x01550200, 0xffe1]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fixture(rom):
    need(len(rom) == 65536 and hashlib.sha256(rom).hexdigest() == ROM_SHA,
         "Reviewed local ROM image required")
    code = bytearray(0x100)
    pool = 0

    def emit(op):
        code.extend(op.to_bytes(3, "little"))

    def literal(reg, value):
        nonlocal pool
        need(pool < 0x100, "Fixture literal pool overflow")
        struct.pack_into("<I", code, pool, value)
        offset = (pool - ((len(code) + 3) & ~3)) // 4
        emit(1 | reg << 4 | (offset & 0xffff) << 8)  # L32R
        pool += 4

    def save(word):
        literal(8, DRAM)
        emit(0x6002 | 2 << 4 | 8 << 8 | word << 16)  # S32I a2,a8

    def snapshot(address, word):
        literal(3, address)
        emit(0x2002 | 2 << 4 | 3 << 8)  # L32I a2,a3,0
        save(word)

    def force(reg, selector, data):
        literal(2, reg)
        literal(3, selector)
        literal(4, data)
        literal(0, 0x4000747c)
        emit(0x0000c0)  # CALLX0 a0; ROM packs/polls/clears the command.

    def read(reg, selector, word):
        literal(2, reg)
        literal(3, selector)
        literal(0, 0x400074d8)
        emit(0x0000c0)  # CALLX0 a0; actual ROM division/extraction runs.
        save(word)

    literal(1, DRAM + 0x1000)
    force(2, 1, 0x81)
    read(2, 1, 1)
    snapshot(0x60000594, 2)
    snapshot(0x600005a0, 3)
    force(1, 2, 0x55)
    read(1, 2, 4)
    read(2, 1, 5)
    force(0, 3, 0x1ff)
    read(1, 1, 6)  # Aliases the field written through (0,3).
    read(0, 4, 7)  # Reader selector4 aliases selector3; no selector4 write.
    snapshot(0x600005a8, 8)
    snapshot(0x60000594, 9)
    literal(2, DONE)
    emit(0x0020c0)  # MEMW before the final completion store.
    save(0)
    emit(0x007000 | 15 << 8)  # WAITI15; avoid a host-time-dependent spin log.
    emit(0xffff06)  # J . if an external event resumes the CPU.

    segments = [(IRAM, bytes(code), 5), (DRAM, bytes(64), 6),
                (TABLE, SELECTORS, 6), (ROM, rom, 5)]
    image = bytearray(0x100)
    ident = b"\x7fELF\x01\x01\x01" + bytes(9)
    struct.pack_into("<16sHHIIIIIHHHHHH", image, 0, ident, 2, 94, 1,
                     IRAM + 0x100, 52, 0, 0, 52, 32, len(segments), 0, 0, 0)
    for index, (address, payload, flags) in enumerate(segments):
        image.extend(bytes((-len(image)) & 15))
        offset = len(image)
        image.extend(payload)
        struct.pack_into("<8I", image, 52 + index * 32, 1, offset, address,
                         address, len(payload), len(payload), flags, 4)
    return bytes(image)


def run(qemu, elf, out, report):
    folder = out / "tcg"
    folder.mkdir()
    log = folder / "rom-exec.log"
    name = "esp8266-pbus-rom-" + uuid.uuid4().hex
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(4)
        argv = [str(qemu), "-name", name, "-machine", "esp8266", "-kernel", str(elf),
                "-accel", "tcg,thread=single", "-icount", "shift=3,sleep=off", "-S",
                "-nic", "none", "-display", "none", "-monitor", "none",
                "-serial", "none", "-serial", "none", "-qtest", "stdio", "-qtest-log", "none",
                "-d", "exec,nochain", "-dfilter", "0x4000747c..0x4000754b", "-D", str(log),
                "-qmp", "tcp:127.0.0.1:" + str(listener.getsockname()[1])]
        for prop, value in (("pbus-word-approx", "on"), ("pbus-control-approx", "on"),
                            ("pbus-transfer-approx", "on"), ("sdk-pbus-control", "1"),
                            ("sdk-pbus-word", str(0x1c000000))):
            argv += ["-global", f"driver=esp8266.phy-config,property={prop},value={value}"]
        report["argv"] = argv
        vm = StoppedQTest(argv, folder)
        vm.deadline = time.monotonic() + 20
        quit_ok = False
        try:
            need(vm.read(DRAM) == 0, "Initial fixture mailbox is not zero")
            conn, _ = listener.accept()
            with conn, conn.makefile("rwb") as stream:
                conn.settimeout(3)
                need("QMP" in json.loads(stream.readline(65536)), "QMP greeting")
                qmp(stream, "qmp_capabilities")
                need(qmp(stream, "query-name")["name"] == name, "QMP ownership")
                try:
                    report["passes"] = []
                    for iteration in range(2):
                        need(vm.read(DRAM) == 0, "Mailbox reset was not observed")
                        qmp(stream, "cont")
                        deadline = time.monotonic() + 2
                        while vm.read(DRAM) != DONE and time.monotonic() < deadline:
                            need(not log.exists() or log.stat().st_size <= 4 * 1024**2,
                                 "ROM execution log threshold exceeded")
                            time.sleep(0.005)
                        qmp(stream, "stop")
                        need(not qmp(stream, "query-status")["running"], "Guest stop failed")
                        need(log.stat().st_size <= 4 * 1024**2,
                             "ROM execution log threshold exceeded")
                        values = [vm.read(DRAM + 4 * i) for i in range(len(EXPECTED))]
                        need(values == EXPECTED, "ROM packing/readback/mailbox differs")
                        count = qmp(stream, "qom-get", path="/machine/soc/phy-config",
                                    property="model-pbus-transfer-count")
                        need(type(count) is int and count == 3,
                             "Exactly three modeled transfers per pass required")
                        report["passes"].append(dict(words=values, transfers=count))
                        if iteration == 0:
                            qmp(stream, "system_reset")
                            deadline = time.monotonic() + 2
                            while vm.read(DRAM) != 0 and time.monotonic() < deadline:
                                time.sleep(0.005)
                finally:
                    try:
                        qmp(stream, "quit")
                        quit_ok = vm.proc.wait(timeout=3) == 0
                    except Exception as exc:
                        report["closureFailure"] = type(exc).__name__
        finally:
            vm.close(expected_exit=quit_ok)
            report.update(exitCode=vm.proc.returncode, qmpQuit=quit_ok,
                          eof=vm.eof.is_set(), controllerErrors=len(vm.errors))
        need(quit_ok and vm.eof.is_set() and not vm.errors, "Guest collection failed")
        trace = log.read_text(errors="replace").lower()
        force = sum("trace " in line and "4000747c" in line for line in trace.splitlines())
        reads = sum("trace " in line and "400074d8" in line for line in trace.splitlines())
        need(force == 6 and reads == 10, "Actual ROM function-entry execution counts differ")
        report.update(romForceEntries=force, romReadEntries=reads)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--elf", type=Path)
    parser.add_argument("--qemu", type=Path)
    parser.add_argument("--prepare-only", action="store_true")
    args = parser.parse_args()
    if not args.prepare_only and args.qemu is None:
        parser.error("--qemu is required for execution")
    rom = args.rom.resolve(strict=True)
    generated = fixture(rom.read_bytes())
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    if args.elf is not None:
        elf = args.elf.resolve(strict=True)
        need(elf.read_bytes() == generated, "Frozen fixture differs from source/ROM")
    else:
        elf = out / "pbus-rom-call.elf"
        elf.write_bytes(generated)
    inputs = [Path(__file__).resolve(), rom, elf,
              Path(__file__).with_name("test_esp32_clock_stall.py"),
              Path(__file__).with_name("test_esp32_idf6_compat.py")]
    if args.qemu is not None:
        inputs.append(args.qemu.resolve(strict=True))
    pins = {str(path): digest(path) for path in inputs}
    report = dict(passed=False, executed=False, componentOnly=True,
                  sdkBootQualified=False, physicalPbusQualified=False,
                  windowMirroringAssumed=True, modeledWireLatencyNs=0,
                  selectorTableSuppliedByFixture=True, hostResetUsedForComponent=True,
                  radioHardwareAccessed=False, inputs=pins)
    try:
        if not args.prepare_only:
            report["executed"] = True
            run(args.qemu.resolve(strict=True), elf, out, report)
        report["passed"] = True
    except Exception as exc:
        report["failure"] = type(exc).__name__
        if isinstance(exc, RuntimeError) and len(str(exc)) < 90:
            report["reason"] = str(exc)
    finally:
        report["inputsUnchanged"] = all(digest(path) == pins[str(path)] for path in inputs)
        report["passed"] = report["passed"] and report["inputsUnchanged"]
        (out / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({key: report.get(key) for key in
                     ("passed", "executed", "failure", "reason", "romForceEntries", "romReadEntries")}))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
