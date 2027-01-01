#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Execute the retained RFPLL-named ROM reset sequence through actual MMIO.

The fixture supplies a RAM callback table, two synthetic bank seeds and
the already-local ROM. It changes no ROM code. This is a component contract,
not SDK startup, a physical RF/PLL reset or calibration result.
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

ROM, IRAM, DRAM = 0x40000000, 0x40100000, 0x3ffe8000
TABLE, PHY_POINTER = 0x3ffe9000, 0x3fffc730
ROM_READ, ROM_WRITE, ROM_RESET = 0x40007268, 0x400072d8, 0x40007868
ROM_SHA = "32f199bf10da9a08c6c4e1b556b29c7606656b8a6d04e4f17d5afa74e5d98c68"
DONE = 0x8266c6f3
EXPECTED = [DONE, 0xa5, 0xc0, 0x35, 0x44]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fixture(rom):
    need(len(rom) == 65536 and hashlib.sha256(rom).hexdigest() == ROM_SHA,
         "Reviewed local ROM image required")
    need(struct.unpack_from("<I", rom, 0x6158)[0] == PHY_POINTER,
         "ROM callback-table pointer literal differs")
    code = bytearray(0x100)
    pool = 0

    def emit(op):
        code.extend(op.to_bytes(3, "little"))

    def literal(reg, value):
        nonlocal pool
        need(pool < 0x100, "Fixture literal pool overflow")
        struct.pack_into("<I", code, pool, value)
        offset = (pool - ((len(code) + 3) & ~3)) // 4
        emit(1 | reg << 4 | (offset & 0xffff) << 8)
        pool += 4

    def save(word):
        literal(8, DRAM)
        emit(0x6002 | 2 << 4 | 8 << 8 | word << 16)

    def read(block, host, reg, word):
        literal(2, block)
        literal(3, host)
        literal(4, reg)
        literal(0, ROM_READ)
        emit(0x0000c0)
        save(word)

    literal(1, DRAM + 0x3000)
    literal(2, 0x77)
    literal(3, 0)
    literal(4, 15)
    literal(5, 0x44)
    literal(0, ROM_WRITE)
    emit(0x0000c0)  # Seed the independently retained legacy host0 bank.
    literal(2, 0x63)
    literal(3, 0)
    literal(4, 3)
    literal(5, 0x35)
    literal(0, ROM_WRITE)
    emit(0x0000c0)  # Synthetic SDM-bank isolation seed.
    literal(0, ROM_RESET)
    emit(0x0000c0)  # Actual ROM issues the five reviewed writes.
    read(0x62, 1, 10, 1)
    read(0x62, 1, 11, 2)
    read(0x63, 0, 3, 3)
    read(0x77, 0, 15, 4)
    literal(2, DONE)
    emit(0x0020c0)
    save(0)
    emit(0x007f00)
    emit(0xffff06)
    data = bytearray(128)
    callbacks = bytearray(256)
    struct.pack_into("<I", callbacks, 144, ROM_READ)
    struct.pack_into("<I", callbacks, 152, ROM_WRITE)
    segments = [(IRAM, bytes(code), 5), (DRAM, bytes(data), 6),
                (TABLE, bytes(callbacks), 6), (PHY_POINTER, struct.pack("<I", TABLE), 6),
                (ROM, rom, 5)]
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
    name = "esp8266-rfpll-reset-rom-" + uuid.uuid4().hex
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(4)
        argv = [str(qemu), "-name", name, "-machine", "esp8266,rtc-power-approx=on",
                "-kernel", str(elf), "-accel", "tcg,thread=single", "-icount", "shift=3,sleep=off",
                "-S", "-nic", "none", "-display", "none", "-monitor", "none",
                "-serial", "none", "-serial", "none", "-qtest", "stdio", "-qtest-log", "none",
                "-d", "exec,nochain", "-dfilter", "0x40007268..0x4000738b,0x40007868..0x400078da",
                "-D", str(log), "-qmp", "tcp:127.0.0.1:" + str(listener.getsockname()[1])]
        for prop in ("rf-i2c-host1-approx", "rf-i2c-channel-approx", "rf-i2c-pll-reset-approx"):
            argv += ["-global", f"driver=esp8266.sar,property={prop},value=on"]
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
                                 "ROM component log threshold exceeded")
                            time.sleep(0.005)
                        qmp(stream, "stop")
                        need(not qmp(stream, "query-status")["running"], "Guest stop failed")
                        need(log.stat().st_size <= 4 * 1024**2, "ROM component log threshold exceeded")
                        values = [vm.read(DRAM + 4 * i) for i in range(len(EXPECTED))]
                        need(values == EXPECTED, "ROM reset-sequence bytes/bank isolation/mailbox differs")
                        count = qmp(stream, "qom-get", path="/machine/soc/sar", property="i2c-completions")
                        host1 = qmp(stream, "qom-get", path="/machine/soc/sar", property="model-host1-completions")
                        need(type(count) is int and count == 11 and type(host1) is int and host1 == 6,
                             "Actual bus/host ownership completion count differs")
                        report["passes"].append(dict(words=values, busCompletions=count, host1Completions=host1))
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
        entries = {key: sum("trace " in line and hex(pc)[2:] in line for line in trace.splitlines())
                   for key, pc in (("resetEntries", ROM_RESET), ("i2cWriteEntries", ROM_WRITE), ("i2cReadEntries", ROM_READ))}
        need(entries == dict(resetEntries=2, i2cWriteEntries=14, i2cReadEntries=8),
             "Actual ROM function-entry counts differ")
        report.update(entries)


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
        need(elf.read_bytes() == generated, "Frozen ROM fixture differs from source authority")
    else:
        elf = out / "rfpll-reset-rom-call.elf"
        elf.write_bytes(generated)
    inputs = [Path(__file__).resolve(), rom, elf,
              Path(__file__).with_name("test_esp32_clock_stall.py"),
              Path(__file__).with_name("test_esp32_idf6_compat.py")]
    if args.qemu is not None:
        inputs.append(args.qemu.resolve(strict=True))
    pins = {str(path): digest(path) for path in inputs}
    report = dict(passed=False, executed=False, componentOnly=True,
                  sdkBootQualified=False, physicalRfPllResetQualified=False,
                  callbackTableSuppliedByFixture=True, syntheticBankSeeds=True,
                  hostResetUsedForComponent=True, radioHardwareAccessed=False, inputs=pins)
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
                     ("passed", "executed", "failure", "reason", "resetEntries", "i2cWriteEntries", "i2cReadEntries")}))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
