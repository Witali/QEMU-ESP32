#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Observe the unchanged SDK04 example, guest-time delays and application reboot.

Read-only WDEV counter samples bracket UART markers. No guest code, ROM call,
interrupt, reset or clock is injected. Writes use the trace tool's fresh output
flash copy. This checks our explicit model approximations, not silicon timing.

The human-authorized ESP8266 delay tolerance is +/-10%. Keep the original
+/-3% result as a calibration reference; neither policy changes guest clocks
or proves normal application reset.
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
DELAY_TOLERANCE_US = 100000  # ESP8266 application-observation policy only.
STRICT_REFERENCE_TOLERANCE_US = 30000


def delay_within_bounds(low, high, tolerance_us):
    return (low is not None and high is not None and
            EXPECTED_DELAY_US - tolerance_us <= low <= high <=
            EXPECTED_DELAY_US + tolerance_us)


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
                    passed=valid and delay_within_bounds(low, high, DELAY_TOLERANCE_US),
                    strictReferencePassed=valid and delay_within_bounds(
                        low, high, STRICT_REFERENCE_TOLERANCE_US)))
        reset = (len(greetings) >= 2 and restarts and
                 greetings[0]["epoch"] < greetings[1]["epoch"] and
                 restarts[0]["hostElapsed"] < greetings[1]["hostElapsed"])
        no_panic = not re.search(r"panic|abort\(\)|exception cause|Fatal", uart,
                                 re.IGNORECASE)
        result.update(markers=self.markers, counterResets=self.counter_resets,
                      countdownSequenceComplete=sequence,
                      delayIntervals=intervals, timingToleranceUs=DELAY_TOLERANCE_US,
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
                  experimentalRtcPowerApprox=True, privateWritableFlash=True)
    observer = SdkObserver(out / "uart.bin")
    try:
        trace(args.qemu.resolve(), args.rom.resolve(), args.flash.resolve(),
              out, 18, result, True, True, True, observer)
        observer.assess(out, result)
    finally:
        (out / "report.json").write_text(json.dumps(result, indent=2) + "\n",
                                         encoding="utf-8")
        print(json.dumps(result))
    need(result["sdkHelloCyclePassed"], "SDK Hello World cycle incomplete")


if __name__ == "__main__":
    main()
