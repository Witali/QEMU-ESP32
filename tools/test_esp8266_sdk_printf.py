#!/usr/bin/env python3
"""Run the actual SDK printf component in a small RAM guest, twice across reset."""
import argparse
import json
from pathlib import Path
import sys
import time

sys.dont_write_bytecode = True
from test_esp8266_bringup import DRAM, digest, need, qmp, run

MARKER = 0x8266B001
CONSOLE = (b"Hello world from ESP8266 SDK ets_printf!\n"
           b"decimal=12345 signed=-7 hex=00008266 string=ready percent=%\n")


def check(vm, stream, result):
    result["passes"] = []
    for iteration in range(2):
        need(vm.read(DRAM) == 0, "SDK mailbox not restored")
        qmp(stream, "cont")
        deadline = time.monotonic() + 2
        while vm.read(DRAM) != MARKER and time.monotonic() < deadline:
            time.sleep(0.005)
        qmp(stream, "stop")
        need(not qmp(stream, "query-status")["running"], "SDK guest stop")
        observed = vm.read(DRAM)
        need(observed == MARKER, "SDK printf marker missing")
        result["passes"].append(observed)
        if iteration == 0:
            qmp(stream, "system_reset")
            deadline = time.monotonic() + 2
            while vm.read(DRAM) != 0 and time.monotonic() < deadline:
                time.sleep(0.005)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("qemu", "elf", "out"):
        parser.add_argument("--" + name, type=Path, required=True)
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    here = Path(__file__).resolve()
    inputs = {"qemu": args.qemu.resolve(strict=True), "elf": args.elf.resolve(strict=True),
              "fixture": here, "runner": here.with_name("test_esp8266_bringup.py"),
              "qmp": here.with_name("test_esp32_clock_stall.py"),
              "qtest": here.with_name("test_esp32_idf6_compat.py")}
    pins = {name: digest(path) for name, path in inputs.items()}
    report = {"passed": False, "kind": "SDK source component, RAM entry, no RTOS boot",
              "sha256": pins}
    try:
        run(inputs["qemu"], inputs["elf"], out, report, check, CONSOLE * 2)
        report["passed"] = True
    except Exception as exc:
        report["failure"] = type(exc).__name__ + ": " + str(exc)
    finally:
        report["unchanged"] = pins == {name: digest(path) for name, path in inputs.items()}
        report["passed"] &= report["unchanged"]
        (out / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
