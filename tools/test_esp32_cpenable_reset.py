#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check the upstream empirical CPENABLE reset policy on both classic cores.

This compatibility oracle comes from upstream's measured reset policy, not
an independently documented CPENABLE value in the public ESP32 TRM.
Synthetic LX6 reset stubs; no SDK, application or physical device is used.
"""

import argparse
import json
from pathlib import Path
import struct
import sys
import time

sys.dont_write_bytecode = True
from test_esp32_clock_stall import (  # noqa: E402
    APP_CLK, APP_STALL, DRAM, ROM_NAMES, digest, need, qmp, run_machine,
)


def stub(core):
    data = bytearray(0x400)

    def emit(value):
        data.extend(value.to_bytes(3, "little"))

    def literal(reg, value):
        slot = reg * 4
        struct.pack_into("<I", data, slot, value)
        offset = (slot - ((len(data) + 3) & ~3)) // 4
        emit(1 | reg << 4 | (offset & 0xffff) << 8)

    def store(reg, word):
        emit(0x6002 | reg << 4 | 2 << 8 | word << 16)

    literal(2, DRAM + core * 16)
    literal(3, 0xc0decafe)
    literal(4, 0)
    emit(0x03e000 | 7 << 4)  # RSR a7, CPENABLE
    store(7, 0)
    emit(0x13e000 | 4 << 4)  # WSR a4, CPENABLE
    emit(0x002010)          # RSYNC
    emit(0x03e000 | 7 << 4)
    store(7, 1)
    store(3, 2)
    emit(0xffff06)          # J .
    return data


def exercise(vm, stream, result):
    def sample(core, phase):
        addr = DRAM + core * 16
        qmp(stream, "cont")
        deadline = time.monotonic() + 2
        while vm.read(addr + 8) != 0xc0decafe and time.monotonic() < deadline:
            time.sleep(.005)
        qmp(stream, "stop")
        words = [vm.read(addr + 4 * i) for i in range(3)]
        result[phase] = words
        need(words == [0xff, 0, 0xc0decafe], "CPENABLE " + phase)

    vm.write(APP_CLK, 0)
    vm.write(APP_STALL, 0)
    sample(0, "power-on-pro")
    need(vm.read(DRAM + 24) == 0, "APP ran while gated")
    vm.write(APP_CLK, 1)
    sample(1, "power-on-app")

    for core in (0, 1):
        peer_marker = DRAM + (1 - core) * 16 + 8
        sentinel = 0x51a71000 | core
        # A reset peer would write its normal marker again; comparing that
        # marker with itself cannot detect accidental peer re-execution.
        vm.write(peer_marker, sentinel)
        for word in range(3):
            vm.write(DRAM + core * 16 + word * 4, 0)
        # RTC_CNTL_OPTIONS0 SW_PROCPU_RESET / SW_APPCPU_RESET.
        vm.write(0x3ff48000, 1 << (5 - core))
        sample(core, "cpu-reset-" + str(core))
        result["peer-sentinel-after-reset-" + str(core)] = vm.read(peer_marker)
        need(vm.read(peer_marker) == sentinel,
             "CPU-only reset disturbed peer mailbox")

    for core in (0, 1):
        for word in range(3):
            vm.write(DRAM + core * 16 + word * 4, 0)
    stream.write(b'{"execute":"system_reset"}\n')
    stream.flush()
    returned = reset = False
    for _ in range(16):
        reply = json.loads(stream.readline(65536))
        need("error" not in reply, "System reset rejected")
        returned |= "return" in reply
        reset |= reply.get("event") == "RESET"
        if returned and reset:
            break
    need(returned and reset, "Missing reset event or response")
    sample(0, "system-reset-pro")
    vm.write(APP_CLK, 1)
    vm.write(APP_STALL, 0)
    sample(1, "system-reset-app")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    qemu = args.qemu.resolve(strict=True)
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    for core, name in enumerate(ROM_NAMES):
        (out / name).write_bytes(stub(core))
    inputs = [qemu, Path(__file__), Path(__file__).with_name(
        "test_esp32_clock_stall.py"), Path(__file__).with_name(
        "test_esp32_idf6_compat.py"), *(out / n for n in ROM_NAMES)]
    before = [digest(path) for path in inputs]
    report = {"passed": False, "input_sha256": before}
    try:
        run_machine(qemu, out, out, report,
                    ["-accel", "tcg,thread=single", "-icount", "shift=3,sleep=on"],
                    exercise)
        report["passed"] = True
    except Exception as exc:
        report["failure"] = type(exc).__name__
        report["reason"] = str(exc) if len(str(exc)) < 80 else "See local logs"
    finally:
        report["unchanged"] = before == [digest(path) for path in inputs]
        report["passed"] &= report["unchanged"]
        (out / "report.json").write_text(json.dumps(report, indent=2) + "\n",
                                         encoding="utf-8")
    print(json.dumps(report, indent=2))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
