#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Finite vendor-free mask/exception/debugger checks for LX106, LX6 and LX7.

--prepare-only writes fixtures and never starts a guest. Runtime requires a
separately frozen product and assigned outer owner. The baseline discriminator
records the old masked-access stall; it does not qualify a corrected model.
"""

import argparse
import hashlib
import json
from pathlib import Path
import re
import socket
import sys
import time
import uuid

sys.dont_write_bytecode = True
from test_esp32_clock_stall import qmp
from test_esp32_idf6_compat import StoppedQTest, need
from xtensa_watchpoint_fixture import CORES, DONE, INITIAL, fixture


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class Rsp:
    """ACK-mode client limited to the fixture's one insertion/removal pair."""
    def __init__(self, connection, kind, address):
        self.connection = connection
        size = 3 if kind == 1 else 4
        self.insert = f"Z{kind},{address:x},{size}"
        self.remove = f"z{kind},{address:x},{size}"
        self.allowed = {"?", "c", self.insert, self.remove}

    def byte(self, deadline):
        left = deadline - time.monotonic()
        need(left > 0, "RSP deadline")
        self.connection.settimeout(min(left, 2))
        raw = self.connection.recv(1)
        need(len(raw) == 1, "RSP EOF")
        return raw

    def packet(self, deadline):
        need(self.byte(deadline) == b"$", "RSP packet prefix")
        data = bytearray()
        while True:
            byte = self.byte(deadline)
            if byte == b"#":
                break
            data += byte
            need(len(data) <= 4096, "RSP packet limit")
        checksum = self.byte(deadline) + self.byte(deadline)
        need(re.fullmatch(b"[0-9a-fA-F]{2}", checksum) is not None,
             "RSP checksum encoding")
        need(int(checksum, 16) == sum(data) & 255, "RSP checksum mismatch")
        self.connection.sendall(b"+")
        need(not any(byte in data for byte in (b"}", b"*")),
             "Unexpected RSP escaping/compression")
        return data.decode("ascii")

    def send(self, command):
        need(command in self.allowed, "Undeclared RSP operation")
        data = command.encode("ascii")
        deadline = time.monotonic() + 3
        self.connection.settimeout(2)
        self.connection.sendall(b"$" + data + b"#" +
                                f"{sum(data) & 255:02x}".encode("ascii"))
        need(self.byte(deadline) == b"+", "RSP ACK")
        return deadline

    def exchange(self, command):
        need(command != "c", "Continue has an asynchronous stop reply")
        deadline = self.send(command)
        return self.packet(deadline)

    def resume(self):
        self.send("c")


def cases(baseline):
    for model, core in CORES.items():
        if baseline:
            yield model, "store", "equal", 0
            continue
        for operation in ("store", "load"):
            for condition in ("equal", "above", "below", "excm", "lower",
                              "reprogram", "remove"):
                yield model, operation, condition, 0
            for slot in range(1, core[-1]):
                yield model, operation, "below", slot
        for condition in ("equal", "below", "gdb"):
            yield model, "instruction", condition, 0
        yield model, "store", "gdb", 0


def check_words(words, expected, initial_debug_cause=0):
    need(words[0] == DONE, "Missing instruction/memory progress")
    need(words[1] == expected["expectedCause"], "Wrong debug cause/slot")
    need(words[8] == expected["expectedMemory"], "Wrong watched memory")
    need(words[5] == expected["expectedRegister"], "Wrong access result")
    need(words[9] == expected["expectedCause"], "Debug cause changed after return")
    if expected["expectedCause"]:
        need(words[2] == expected["site"], "Wrong before-access EPC")
        need(words[3] == expected["expectedSavedPs"], "Wrong saved debug mask")
        need(words[4] == expected["expectedHandlerBefore"],
             "Access retired before its debug exception")
    else:
        need(words[2:5] == [0, 0, 0], "Masked/removed watch entered handler")
    if expected["condition"] in ("lower", "reprogram"):
        need(words[7] == initial_debug_cause,
             "Earlier masked/nonmatching access changed debug cause")


def connect_gdb(port, vm):
    deadline = time.monotonic() + 3
    while True:
        try:
            return socket.create_connection(("127.0.0.1", port), timeout=1)
        except (ConnectionRefusedError, TimeoutError):
            need(vm.proc.poll() is None and time.monotonic() < deadline,
                 "Owned GDB listener unavailable")
            time.sleep(.01)


def run_case(qemu, elf, folder, expected, baseline, repeat_reset):
    folder.mkdir()
    name = "xtensa-watchpoint-" + uuid.uuid4().hex
    gdb_connection = None
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(4)
        command = [str(qemu), "-name", name, "-machine", expected["model"],
                   "-kernel", str(elf), "-accel", "tcg,thread=single",
                   "-icount", "shift=3,sleep=off", "-S", "-nic", "none",
                   "-display", "none", "-monitor", "none", "-serial", "none",
                   "-serial", "none", "-qtest", "stdio", "-qtest-log", "none",
                   "-qmp", "tcp:127.0.0.1:" + str(listener.getsockname()[1])]
        if expected["condition"] == "gdb":
            with socket.socket() as reserve:
                reserve.bind(("127.0.0.1", 0))
                gdb_port = reserve.getsockname()[1]
            command += ["-gdb", f"tcp:127.0.0.1:{gdb_port}"]
        result = dict(argv=command, passes=[], passed=False)
        vm = StoppedQTest(command, folder)
        vm.deadline = time.monotonic() + 12
        quit_ok = False
        try:
            vm.read(expected["mailbox"])
            connection, _ = listener.accept()
            with connection, connection.makefile("rwb") as stream:
                connection.settimeout(3)
                need("QMP" in json.loads(stream.readline(65536)), "QMP greeting")
                qmp(stream, "qmp_capabilities")
                need(qmp(stream, "query-name")["name"] == name, "QMP owner")
                rsp = None
                if expected["condition"] == "gdb":
                    gdb_connection = connect_gdb(gdb_port, vm)
                    rsp = Rsp(gdb_connection, expected["gdbKind"], expected["gdbBreakpoint"])
                    need(rsp.exchange("?").startswith(("S", "T")), "Initial GDB stop")
                    need(rsp.exchange(rsp.insert) == "OK", "GDB insertion")
                repetitions = 2 if repeat_reset else 1
                for iteration in range(repetitions):
                    if iteration:
                        qmp(stream, "system_reset")
                        # Synthetic fixture mailbox only; no SDK code is patched.
                        for index in range(10):
                            vm.write(expected["mailbox"] + index * 4, 0)
                        vm.write(expected["target"], INITIAL)
                    before = qmp(stream, "human-monitor-command", **{
                        "command-line": "info registers"})
                    match = re.search(r"\bDEBUGCAUSE=([0-9a-fA-F]{8})\b", before)
                    need(match is not None, "Initial CPU0 DEBUGCAUSE missing")
                    initial_debug_cause = int(match[1], 16)
                    if rsp is None:
                        qmp(stream, "cont")
                    else:
                        # RSP 'c' enables QEMU's asynchronous stop notification;
                        # QMP cont alone intentionally does not arm that reply.
                        rsp.resume()
                    row = dict(iteration=iteration, initialDebugCause=initial_debug_cause)
                    result["passes"].append(row)
                    if rsp is not None:
                        stop = rsp.packet(time.monotonic() + 3)
                        need(stop.startswith("T05"), "GDB watch/break stop missing")
                        if expected["gdbKind"] == 2:
                            need(f"watch:{expected['target']:x};" in stop,
                                 "Wrong GDB watchpoint address")
                            need(vm.read(expected["target"]) == INITIAL,
                                 "GDB store was not stopped before access")
                        need(not qmp(stream, "query-status")["running"], "GDB stop state")
                        need(rsp.exchange(rsp.remove) == "OK", "GDB removal")
                        row["debuggerStop"] = stop
                        rsp.resume()
                    deadline = time.monotonic() + (1 if baseline else 2)
                    while vm.read(expected["mailbox"]) != DONE and time.monotonic() < deadline:
                        time.sleep(.005)
                    qmp(stream, "stop")
                    need(not qmp(stream, "query-status")["running"], "CPU did not stop")
                    if rsp is not None:
                        halt = rsp.packet(time.monotonic() + 3)
                        need(halt.startswith("T02"), "Expected controller pause notification")
                        row["controllerPause"] = halt
                    words = [vm.read(expected["mailbox"] + index * 4) for index in range(10)]
                    row["words"] = words
                    if baseline:
                        need(words[0] == 0 and words[1] == 0,
                             "Baseline did not retain the declared masked stall")
                        row["registerSnapshots"] = []
                        for sample in range(2):
                            if sample:
                                qmp(stream, "cont")
                                time.sleep(.05)
                                qmp(stream, "stop")
                            registers = qmp(stream, "human-monitor-command", **{
                                "command-line": "info registers"})
                            row["registerSnapshots"].append(registers)
                            fields = {"PC": expected["site"],
                                      "PS": expected["expectedSavedPs"],
                                      "DBREAKA0": expected["target"],
                                      "DBREAKC0": 0x80000038, "DEBUGCAUSE": 0}
                            for register, value in fields.items():
                                need(f"{register}={value:08x}" in registers,
                                     "Baseline register discriminator: " + register)
                    else:
                        check_words(words, expected, initial_debug_cause)
                    row["passed"] = True
                qmp(stream, "quit")
                quit_ok = vm.proc.wait(timeout=3) == 0
        finally:
            try:
                vm.close(expected_exit=quit_ok)
            finally:
                if gdb_connection is not None:
                    gdb_connection.close()
            result.update(exitCode=vm.proc.returncode, qmpQuit=quit_ok,
                          eof=vm.eof.is_set(), controllerErrors=len(vm.errors))
            (folder / "report.json").write_text(json.dumps(result, indent=2) + "\n")
        need(quit_ok and not vm.errors and vm.eof.is_set(), "Guest collection")
        result["passed"] = True
        (folder / "report.json").write_text(json.dumps(result, indent=2) + "\n")
        return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--prepare-only", action="store_true")
    parser.add_argument("--expect-masked-stall", action="store_true")
    args = parser.parse_args()
    if not args.prepare_only and args.qemu is None:
        parser.error("--qemu required for runtime")
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    prerequisites = [Path(__file__), Path(__file__).with_name("xtensa_watchpoint_fixture.py"),
                     Path(__file__).with_name("test_esp32_clock_stall.py"),
                     Path(__file__).with_name("test_esp32_idf6_compat.py")]
    if not args.prepare_only:
        prerequisites.append(args.qemu.resolve(strict=True))
    pins = {str(path): digest(path) for path in prerequisites}
    report = dict(passed=False, executed=False, cases=[], baselineDiscriminator=args.expect_masked_stall,
                  correctedModelQualified=False, maxConcurrentVms=1)
    try:
        for model, operation, condition, slot in cases(args.expect_masked_stall):
            key = f"{model}-{operation}-{condition}-{slot}"
            elf, expected = fixture(model, operation, condition, slot)
            path = out / (key + ".elf")
            path.write_bytes(elf)
            row = dict(name=key, fixtureSHA256=digest(path), expected=expected)
            report["cases"].append(row)
            if not args.prepare_only:
                report["executed"] = True
                row["result"] = run_case(args.qemu.resolve(), path, out / key, expected,
                    args.expect_masked_stall, operation == "store" and condition == "lower")
        report["passed"] = True
        report["correctedModelQualified"] = report["executed"] and not args.expect_masked_stall
    finally:
        report["inputsUnchanged"] = pins == {str(path): digest(path) for path in prerequisites}
        report["passed"] = report["passed"] and report["inputsUnchanged"]
        (out / "report.json").write_text(json.dumps(report, indent=2) + "\n")
        summary = {key: report[key] for key in (
            "passed", "executed", "baselineDiscriminator", "correctedModelQualified",
            "maxConcurrentVms", "inputsUnchanged")}
        summary["caseCount"] = len(report["cases"])
        print(json.dumps(summary), flush=True)
    need(report["passed"], "Watchpoint family incomplete")


if __name__ == "__main__":
    main()
