#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Observe the unchanged SDK04 example, guest-time delays and application reboot.

Accepted UART LF virtual timestamps measure delays at +/-2%. The explicit
sleep=off profile avoids importing host idle-wakeup lateness into virtual time;
it is not a wall-clock or instruction-cycle accuracy claim. Read-only WDEV
polling remains a separate historical diagnostic. No guest code, ROM call,
interrupt, reset or clock is injected. Writes use a fresh output flash copy.
The original +/-3% negative and +/-10% reassessment remain immutable evidence.
"""

import argparse
import json
from pathlib import Path
import re
import time

from test_esp8266_bringup import digest
from test_esp32_idf6_compat import need
from trace_esp8266_rom_boot import trace

EXPECTED_DELAY_US = 1000000
DELAY_TOLERANCE_US = 20000  # ESP8266 corrected virtual-time policy only.
COUNTER_POLL_TOLERANCE_US = 100000  # Historical host-paced observer policy.
STRICT_REFERENCE_TOLERANCE_US = 30000  # Historical name kept for callers.


def delay_within_bounds(low, high, tolerance_us):
    return (low is not None and high is not None and
            EXPECTED_DELAY_US - tolerance_us <= low <= high <=
            EXPECTED_DELAY_US + tolerance_us)


def assess_uart_timing(uart, log):
    """Join every completed UART line to its model-side accepted-LF timestamp."""
    lines = uart.split(b"\n")[:-1]
    stamps = [int(value) for value in re.findall(
        r"esp8266\.uart: diagnostic line tx-only=0 virtual-ns=(\d+)", log)]
    joined = (bool(lines) and len(stamps) == len(lines) and
              all(second >= first for first, second in zip(stamps, stamps[1:])))
    markers = []
    if joined:
        for line, stamp in zip(lines, stamps):
            text = line.rstrip(b"\r").decode("ascii", "replace")
            match = re.fullmatch(r"Restarting in (10|[0-9]) seconds\.\.\.", text)
            kind = ("countdown" if match else "greeting" if
                    text == "Hello world!" else "restart" if
                    text == "Restarting now." else None)
            if kind:
                markers.append(dict(kind=kind,
                    value=int(match[1]) if match else None, virtualNs=stamp))
    expected = ([("greeting", None)] + [("countdown", i) for i in range(10, -1, -1)] +
                [("restart", None)])
    sequence = [(m["kind"], m["value"]) for m in markers[:13]] == expected
    intervals = []
    if sequence:
        for first, second in zip(markers[1:12], markers[2:13]):
            ns = second["virtualNs"] - first["virtualNs"]
            passed = abs(ns - EXPECTED_DELAY_US * 1000) <= DELAY_TOLERANCE_US * 1000
            reference = abs(ns - EXPECTED_DELAY_US * 1000) <= STRICT_REFERENCE_TOLERANCE_US * 1000
            intervals.append(dict(fromValue=first["value"], toKind=second["kind"],
                observedNs=ns, lowerUs=ns / 1000, upperUs=ns / 1000,
                passed=passed, historicalThreePercentPassed=reference))
    return dict(uartTimestampJoinValid=joined, uartLineCount=len(lines),
                timestampLineCount=len(stamps), virtualUartMarkers=markers,
                countdownSequenceComplete=sequence, delayIntervals=intervals,
                delayMeasurement="accepted UART LF virtual timestamps",
                expectedDelayUs=EXPECTED_DELAY_US,
                timingToleranceUs=DELAY_TOLERANCE_US, timingTolerancePercent=2,
                delayTimingVerified=len(intervals) == 11 and all(i["passed"] for i in intervals),
                historicalThreePercentTimingToleranceUs=STRICT_REFERENCE_TOLERANCE_US,
                historicalThreePercentDelayTimingVerified=len(intervals) == 11 and
                all(i["historicalThreePercentPassed"] for i in intervals))


def apply_uart_timing(result, uart, log):
    """Replace timing assessment only; a timing pass cannot prove SDK reset."""
    result["counterPollDelayIntervals"] = result.get("delayIntervals", [])
    result["counterPollTimingToleranceUs"] = result.get("timingToleranceUs")
    result["counterPollDelayTimingVerified"] = result.get("delayTimingVerified", False)
    result["strictReferenceMeasurement"] = "historical WDEV counter-poll brackets"
    result.update(assess_uart_timing(uart, log))
    result["sdkHelloCyclePassed"] = bool(
        result["countdownSequenceComplete"] and result["delayTimingVerified"] and
        result.get("guestApplicationResetVerified") and result.get("noPanicText") and
        result.get("diagnosticCollected") and result.get("qmpQuit") and
        result.get("exitCode") == 0)


class SdkObserver:
    def __init__(self, uart):
        self.uart = uart
        self.offset = 0
        self.previous = None
        self.epoch = 0
        self.markers = []
        self.counter_resets = []
        self.started = time.monotonic()

    def poll(self, vm):
        before = vm.read(0x3ff20c00)
        raw = self.uart.read_bytes() if self.uart.exists() else b""
        after = vm.read(0x3ff20c00)
        crossed = (self.previous is not None and before < self.previous)
        crossed |= after < before
        if crossed:
            self.counter_resets.append(dict(previous=self.previous,
                                           before=before, after=after))
            self.epoch += 1
        end = raw.rfind(b"\n") + 1
        for line in raw[self.offset:end].splitlines():
            text = line.decode("ascii", "replace")
            match = re.fullmatch(r"Restarting in (10|[0-9]) seconds\.\.\.", text)
            kind = ("countdown" if match else "greeting" if
                    text == "Hello world!" else "restart" if
                    text == "Restarting now." else None)
            if kind:
                self.markers.append(dict(kind=kind,
                    value=int(match[1]) if match else None, epoch=self.epoch,
                    lowerUs=self.previous if not crossed else None,
                    upperUs=after, hostElapsed=time.monotonic() - self.started))
        self.offset = end
        self.previous = before if after >= before else after
        return sum(m["kind"] == "greeting" for m in self.markers) >= 2

    def assess(self, out, result):
        # Preserve the historical polling contract for imported callers. The
        # SDK CLI below separately applies the higher-resolution +/-2% check.
        uart = self.uart.read_bytes().decode("ascii", "replace")
        countdown = [m for m in self.markers if m["kind"] == "countdown"]
        restarts = [m for m in self.markers if m["kind"] == "restart"]
        greetings = [m for m in self.markers if m["kind"] == "greeting"]
        cycle = countdown[:11]
        sequence = [m["value"] for m in cycle] == list(range(10, -1, -1))
        intervals = []
        if sequence and restarts:
            for first, second in zip(cycle, cycle[1:] + restarts[:1]):
                valid = (first["epoch"] == second["epoch"] and
                         first["lowerUs"] is not None and
                         second["lowerUs"] is not None)
                low = second["lowerUs"] - first["upperUs"] if valid else None
                high = second["upperUs"] - first["lowerUs"] if valid else None
                intervals.append(dict(fromValue=first["value"],
                    toKind=second["kind"], lowerUs=low, upperUs=high,
                    passed=valid and delay_within_bounds(low, high, COUNTER_POLL_TOLERANCE_US),
                    strictReferencePassed=valid and delay_within_bounds(
                        low, high, STRICT_REFERENCE_TOLERANCE_US)))
        reset = (len(greetings) >= 2 and restarts and
                 greetings[0]["epoch"] < greetings[1]["epoch"] and
                 restarts[0]["hostElapsed"] < greetings[1]["hostElapsed"])
        no_panic = not re.search(r"panic|abort\(\)|exception cause|Fatal", uart,
                                 re.IGNORECASE)
        result.update(markers=self.markers, counterResets=self.counter_resets,
                      countdownSequenceComplete=sequence,
                      delayIntervals=intervals, timingToleranceUs=COUNTER_POLL_TOLERANCE_US,
                      timingTolerancePercent=10,
                      expectedDelayUs=EXPECTED_DELAY_US,
                      delayTimingVerified=len(intervals) == 11 and
                      all(i["passed"] for i in intervals),
                      strictReferenceTimingToleranceUs=STRICT_REFERENCE_TOLERANCE_US,
                      strictReferenceDelayTimingVerified=len(intervals) == 11 and
                      all(i["strictReferencePassed"] for i in intervals),
                      guestApplicationResetVerified=bool(reset and no_panic),
                      greetingCount=len(greetings), noPanicText=no_panic,
                      guestCodePatched=False, hostResetInjected=False,
                      siliconTimingQualified=False)
        result["sdkHelloCyclePassed"] = bool(
            sequence and result["delayTimingVerified"] and
            result["guestApplicationResetVerified"] and
            result.get("diagnosticCollected") and result.get("qmpQuit"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("qemu", "rom", "flash", "out"):
        parser.add_argument("--" + name, type=Path, required=True)
    args = parser.parse_args()
    need(digest(args.rom) ==
         "32f199bf10da9a08c6c4e1b556b29c7606656b8a6d04e4f17d5afa74e5d98c68",
         "Expected separately supplied local ESP8266 ROM")
    need(digest(args.flash) ==
         "3c38300d559ce618ad82266c1ad5617b7b2838d9ab6e423aaa679b6c86ae02ad",
         "Expected unchanged official SDK04 example")
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    result = dict(diagnosticCollected=False, sdkHelloCyclePassed=False,
                  runBoundSeconds=18, logStopThresholdBytes=4 * 1024 * 1024,
                  romSHA256=digest(args.rom), flashSHA256=digest(args.flash),
                  experimentalRomZeroClear=True,
                  experimentalRtcPowerApprox=True, privateWritableFlash=True,
                  icountSleep="off", uartVirtualTimestamps=True,
                  hostWallClockTimingQualified=False)
    observer = SdkObserver(out / "uart.bin")
    try:
        trace(args.qemu.resolve(), args.rom.resolve(), args.flash.resolve(),
              out, 18, result, True, True, True, observer,
              icount_sleep="off", uart_timestamps=True)
        observer.assess(out, result)
        apply_uart_timing(result, (out / "uart.bin").read_bytes(),
                          (out / "mmio.log").read_text(errors="replace"))
    finally:
        (out / "report.json").write_text(json.dumps(result, indent=2) + "\n",
                                         encoding="utf-8")
        print(json.dumps(result))
    need(result["sdkHelloCyclePassed"], "SDK Hello World cycle incomplete")


if __name__ == "__main__":
    main()
