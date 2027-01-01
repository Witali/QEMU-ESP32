#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Execute exact local SDK receiver-control leaf bodies in a component ELF.

The two unchanged leaf bodies and six literals are relocated together into
IRAM. This proves their save/restore ABI against the synthetic register model;
it is separate from normal SDK boot, physical receiver behavior and networking.
No vendor instruction bytes or SDK image are embedded in this source file.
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
ROM_SHA = "32f199bf10da9a08c6c4e1b556b29c7606656b8a6d04e4f17d5afa74e5d98c68"
SDK_SHA = "c5ffbdbc29dd252a0d0eb467909c4c19ba3ce578dd8e19b6b4391a89f075487a"
RELOCATION = -0x155000
START, STOP = 0x40258c40 + RELOCATION, 0x40258c84 + RELOCATION
CONTROL, TOGGLE, COMPANION = 0x60009a2c, 0x60009b60, 0x60009b08
CONTROL_INPUT, TOGGLE_INPUT = 0xa52b4567, 0xb61234f0
DONE = 0x8266d652
EXPECTED = [DONE, CONTROL_INPUT, CONTROL_INPUT & ~(1 << 19), 0x08000800,
            TOGGLE_INPUT, CONTROL_INPUT, 0x800, TOGGLE_INPUT]
SDK_LEAVES = ((0x40258c40, 62), (0x40258c84, 45))
SDK_LITERALS = {0x40258c3c: CONTROL, 0x4025626c: COMPANION,
                0x40256d54: 1 << 27, 0x40258c80: 0xfff7ffff,
                0x40256270: 0xf7ffffff, 0x40258bbc: TOGGLE}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fixture(rom, sdk):
    need(len(rom) == 65536 and hashlib.sha256(rom).hexdigest() == ROM_SHA,
         "Reviewed local ROM image required")
    need(hashlib.sha256(sdk).hexdigest() == SDK_SHA, "Reviewed local SDK ELF required")
    at = struct.unpack_from("<I", sdk, 28)[0]
    size, count = struct.unpack_from("<HH", sdk, 42)
    headers = [struct.unpack_from("<8I", sdk, at + i * size) for i in range(count)]

    def payload(address, length):
        for row in headers:
            if row[0] == 1 and row[2] <= address and address + length <= row[2] + row[4]:
                offset = row[1] + address - row[2]
                return sdk[offset:offset + length]
        raise RuntimeError("Required SDK bytes are not file-backed")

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

    def snapshot(address, word):
        literal(3, address)
        emit(0x2002 | 2 << 4 | 3 << 8)
        save(word)

    literal(1, DRAM + 0x1000)
    literal(3, COMPANION)
    literal(2, 0x800)
    emit(0x6002 | 2 << 4 | 3 << 8)
    literal(0, STOP)
    emit(0x0000c0)  # CALLX0 a0: SDK returns the original full word in a2.
    save(1)
    snapshot(CONTROL, 2)
    snapshot(COMPANION, 3)
    snapshot(TOGGLE, 4)
    literal(3, DRAM)
    emit(0x2002 | 2 << 4 | 3 << 8 | 1 << 16)  # Reload the saved SDK argument.
    literal(0, START)
    emit(0x0000c0)
    snapshot(CONTROL, 5)
    snapshot(COMPANION, 6)
    snapshot(TOGGLE, 7)
    literal(2, DONE)
    emit(0x0020c0)
    save(0)
    emit(0x007f00)  # WAITI15, then J . if an external event resumes the CPU.
    emit(0xffff06)
    need(len(code) < 0x1000, "Fixture overlaps relocated SDK authority")
    code.extend(bytes(0x4000 - len(code)))
    occupied = set()
    for address, length in SDK_LEAVES:
        offset = address + RELOCATION - IRAM
        need(0x1000 <= offset and offset + length <= len(code), "Relocated SDK range")
        need(not occupied.intersection(range(offset, offset + length)), "SDK body overlap")
        occupied.update(range(offset, offset + length))
        code[offset:offset + length] = payload(address, length)
    for address, expected in SDK_LITERALS.items():
        raw = payload(address, 4)
        need(struct.unpack("<I", raw)[0] == expected, "SDK literal join failed")
        offset = address + RELOCATION - IRAM
        need(0x1000 <= offset and offset + 4 <= len(code) and
             not occupied.intersection(range(offset, offset + 4)), "SDK literal overlap")
        occupied.update(range(offset, offset + 4))
        code[offset:offset + 4] = raw
    segments = [(IRAM, bytes(code), 5), (DRAM, bytes(64), 6), (ROM, rom, 5)]
    image = bytearray(0x100)
    ident = b"\x7fELF\x01\x01\x01" + bytes(9)
    struct.pack_into("<16sHHIIIIIHHHHHH", image, 0, ident, 2, 94, 1,
                     IRAM + 0x100, 52, 0, 0, 52, 32, len(segments), 0, 0, 0)
    for index, (address, data, flags) in enumerate(segments):
        image.extend(bytes((-len(image)) & 15))
        offset = len(image)
        image.extend(data)
        struct.pack_into("<8I", image, 52 + 32 * index, 1, offset, address,
                         address, len(data), len(data), flags, 4)
    return bytes(image)


def run(qemu, elf, out, report):
    folder = out / "tcg"
    folder.mkdir()
    log = folder / "sdk-exec.log"
    name = "esp8266-dig-rx-sdk-" + uuid.uuid4().hex
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(4)
        argv = [str(qemu), "-name", name, "-machine", "esp8266", "-kernel", str(elf),
                "-accel", "tcg,thread=single", "-icount", "shift=3,sleep=off", "-S",
                "-nic", "none", "-display", "none", "-monitor", "none",
                "-serial", "none", "-serial", "none", "-qtest", "stdio", "-qtest-log", "none",
                "-d", "exec,nochain", "-dfilter", hex(START) + ".." + hex(STOP + 44),
                "-D", str(log), "-qmp", "tcp:127.0.0.1:" + str(listener.getsockname()[1])]
        for prop, value in (("dig-rx-control-approx", "on"),
                            ("sdk-dig-rx-control", str(CONTROL_INPUT)),
                            ("sdk-dig-rx-toggle", str(TOGGLE_INPUT)),
                            ("ant-init-approx", "on"), ("pbus-control-approx", "on")):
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
                                 "SDK component log threshold exceeded")
                            time.sleep(0.005)
                        qmp(stream, "stop")
                        need(not qmp(stream, "query-status")["running"], "Guest stop failed")
                        need(log.stat().st_size <= 4 * 1024**2, "SDK component log threshold exceeded")
                        values = [vm.read(DRAM + 4 * i) for i in range(len(EXPECTED))]
                        need(values == EXPECTED, "SDK save/restore/mailbox differs")
                        report["passes"].append(dict(words=values))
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
        starts = sum("trace " in line and hex(START)[2:] in line for line in trace.splitlines())
        stops = sum("trace " in line and hex(STOP)[2:] in line for line in trace.splitlines())
        need(starts == 2 and stops == 2, "Actual SDK leaf entry counts differ")
        report.update(sdkStartEntries=starts, sdkStopEntries=stops)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", type=Path, required=True)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--elf", type=Path)
    parser.add_argument("--qemu", type=Path)
    parser.add_argument("--prepare-only", action="store_true")
    args = parser.parse_args()
    if not args.prepare_only and args.qemu is None:
        parser.error("--qemu is required for execution")
    rom, sdk = args.rom.resolve(strict=True), args.sdk.resolve(strict=True)
    generated = fixture(rom.read_bytes(), sdk.read_bytes())
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    if args.elf is not None:
        elf = args.elf.resolve(strict=True)
        need(elf.read_bytes() == generated, "Frozen fixture differs from source authority")
    else:
        elf = out / "dig-rx-sdk-call.elf"
        elf.write_bytes(generated)
    inputs = [Path(__file__).resolve(), rom, sdk, elf,
              Path(__file__).with_name("test_esp32_clock_stall.py"),
              Path(__file__).with_name("test_esp32_idf6_compat.py")]
    if args.qemu is not None:
        inputs.append(args.qemu.resolve(strict=True))
    pins = {str(path): digest(path) for path in inputs}
    report = dict(passed=False, executed=False, componentOnly=True,
                  sdkBootQualified=False, physicalReceiverQualified=False,
                  sdkLeafBodiesByteIdentical=True, sdkLeafBodiesRelocated=True,
                  sdkRelocation=RELOCATION, hostResetUsedForComponent=True,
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
                     ("passed", "executed", "failure", "reason", "sdkStartEntries", "sdkStopEntries")}))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
