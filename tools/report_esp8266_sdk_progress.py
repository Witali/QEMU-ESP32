#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Report observed milestones from a collected, immutable SDK04 ROM trace.

This reads existing evidence only. It neither runs a VM nor changes firmware.
Milestone counts are navigation aids, not completion percentages or an
acceptance test for delay timing, guest reset, yoRadio or other chip models.
"""

import argparse
import hashlib
import json
from pathlib import Path
import re


SDK_SOURCE = "89a3f254b63819035f65d9c5dcdae8864f1a6a8a"
FLASH_SHA256 = "3c38300d559ce618ad82266c1ad5617b7b2838d9ab6e423aaa679b6c86ae02ad"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def summarize(root):
    manifest = json.loads((root / "inputs.json").read_text())
    receipt = json.loads((root / "receipt.json").read_text())
    report = json.loads((root / "result/report.json").read_text())
    inputs = root / "inputs"
    if Path(manifest["sourceRoot"]).resolve() != inputs.resolve():
        raise ValueError("Trace input directory does not match its manifest")
    if manifest["sdkSource"] != SDK_SOURCE or report["flashSHA256"] != FLASH_SHA256:
        raise ValueError("This reporter is bound to the unchanged SDK04 example")
    if (receipt["exitCode"] or receipt["changedInputCount"] or
            receipt["timedOut"] or receipt["cleanupRequired"] or
            receipt["activeJobProcessesAtCollection"] or
            receipt["finalJobProcessesAfterCleanup"]):
        raise ValueError("Trace owner did not collect a clean natural closure")
    if not (report["diagnosticCollected"] and report["qmpQuit"] and report["eof"]):
        raise ValueError("Trace is incomplete")
    for name, expected in manifest["pins"].items():
        if digest(inputs / name) != expected:
            raise ValueError("A frozen trace input changed: " + name)
    for name, key in [("uart.bin", "uartSHA256"), ("mmio.log", "mmioLogSHA256")]:
        if digest(root / "result" / name) != report[key]:
            raise ValueError("Collected evidence changed: " + name)
    uart = (root / "result/uart.bin").read_bytes().decode("utf-8", "replace")
    uart = re.sub(r"\x1b\[[0-?]*[ -/]*[@-~]", "", uart)
    log = (root / "result/mmio.log").read_text(errors="replace")
    segments = sorted(set(map(int, re.findall(
        r"\besp_image: segment (\d+): paddr=", uart))))
    greetings = list(re.finditer(r"(?m)^Hello world!\r?$", uart))
    countdown = list(map(int, re.findall(
        r"(?m)^Restarting in (10|[0-9]) seconds\.\.\.\r?$", uart)))
    countdown_cycle = any(countdown[i:i + 11] == list(range(10, -1, -1))
                          for i in range(len(countdown)))
    irq7 = False
    for line in log.splitlines():
        if "xtensa_cpu_do_interrupt(EXC_IRQ)" not in line:
            continue
        match = re.search(r"intset = ([0-9a-f]+), intenable = ([0-9a-f]+)", line)
        if match and int(match[1], 16) & int(match[2], 16) & (1 << 7):
            irq7 = True
    invalid = re.search(r"Invalid (read|write) at addr (0x(?:6000|3ff)[0-9a-f]+)",
                        log, re.IGNORECASE)
    first_mmio = ({"operation": invalid[1].lower(), "address": invalid[2].lower()}
                  if invalid else None)
    observed = {
        "romExecutionStarted": report["romExecutionStarted"],
        "secondStageBootloader": "2nd stage bootloader" in uart,
        "partitionTable": "boot: Partition Table:" in uart,
        "allFiveApplicationSegments": segments == list(range(5)),
        "applicationLoaded": "Loaded app from partition at offset 0x10000" in uart,
        "softwareIrq7Delivered": irq7,
        "firstHelloWorld": bool(greetings),
        "completeCountdownSequence": countdown_cycle,
        "restartText": bool(re.search(r"(?m)^Restarting now\.\r?$", uart)),
        "secondHelloWorld": len(greetings) >= 2,
    }
    return {
        "case": root.name,
        "qemuSource": manifest.get("qemuCodeSource", manifest["source"]),
        "qemuSHA256": manifest["pins"]["bundle/qemu-system-xtensa.exe"],
        "sdkSource": SDK_SOURCE,
        "flashSHA256": FLASH_SHA256,
        "experimentalRomZeroClear": report.get("experimentalRomZeroClear", False),
        "experimentalRtcPowerApprox": report.get("experimentalRtcPowerApprox", False),
        "traceReportSHA256": digest(root / "result/report.json"),
        "ownerReceiptSHA256": digest(root / "receipt.json"),
        "observedMilestones": observed,
        "notObservedMilestones": [name for name, value in observed.items() if not value],
        "applicationSegmentIds": segments,
        "greetingCount": len(greetings),
        "countdownValues": countdown,
        "firstUnsupportedMmio": first_mmio,
        "delayTimingVerified": False,
        "guestResetVerified": False,
        "isAcceptanceTest": False,
        "percentageEstimated": False,
        "newVmOrCompilerLaunched": False,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--case", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    result = summarize(args.case.resolve())
    with args.out.open("x", encoding="utf-8", newline="\n") as stream:
        json.dump(result, stream, indent=2)
        stream.write("\n")
    print(json.dumps(result))


if __name__ == "__main__":
    main()
