#!/usr/bin/env python3
"""Collect one bounded, offline ESP8266 ROM/flash startup diagnostic.

Inputs must be separately supplied local files. This does not download code,
replace ROM functions or establish SDK compatibility from a collected trace.
"""

import argparse
from collections import Counter
import json
from pathlib import Path
import re
import shutil
import socket
import sys
import time
import uuid

sys.dont_write_bytecode = True
from test_esp32_clock_stall import qmp
from test_esp32_idf6_compat import StoppedQTest, need
from test_esp8266_bringup import digest


def registers(stream):
    return qmp(stream, "human-monitor-command",
               **{"command-line": "info registers"})


class LifecycleStream:
    """Keep lifecycle events that the synchronous QMP helper otherwise skips."""

    def __init__(self, stream, events):
        self.stream = stream
        self.events = events

    def __getattr__(self, name):
        return getattr(self.stream, name)

    def readline(self, *args):
        raw = self.stream.readline(*args)
        if raw:
            message = json.loads(raw)
            if "event" in message:
                self.events.append(message["event"])
        return raw


def validate_pbus_transfer_options(enabled, words, control, control_word,
                                   status, status_word):
    need(type(enabled) is bool, "PBUS transfer approximation must be boolean")
    need(words is None or (type(words) in (tuple, list) and len(words) == 5 and
         all(type(word) is int and 0 <= word <= 0xffffffff for word in words)),
         "Synthetic PBUS read window requires five 32-bit words")
    if enabled:
        need(control and status, "PBUS transfer requires mode and status profiles")
        need(not ((control_word or 0) & 0x10002) and
             not ((status_word or 0) & 0x80000000),
             "PBUS transfer requires idle initial status/control without bit16")


def validate_dig_rx_options(enabled, control, toggle):
    need(type(enabled) is bool, "SDK dig-rx approximation must be boolean")
    for label, value in (("control", control), ("toggle", toggle)):
        need(value is None or (type(value) is int and 0 <= value <= 0xffffffff),
             "Synthetic SDK dig-rx " + label + " must fit 32 bits")
    if enabled:
        need(control is not None and toggle is not None,
             "SDK dig-rx approximation requires both explicit synthetic inputs")
    else:
        need(control is None and toggle is None,
             "SDK dig-rx inputs require their explicit approximation")


def validate_rf_channel_control_options(enabled, word):
    need(type(enabled) is bool, "RF-channel control approximation must be boolean")
    need(word is None or (type(word) is int and 0 <= word <= 0xffffffff),
         "Synthetic RF-channel control input must fit 32 bits")
    need((word is not None) == enabled,
         "RF-channel control requires its explicit profile and synthetic input together")


def validate_rf_i2c_pll_reset_options(enabled, host1, channel):
    need(type(enabled) is bool, "RFPLL reset-sequence approximation must be boolean")
    need(not enabled or (host1 is True and channel is True),
         "RFPLL reset sequence requires explicit host1 and channel approximations")


def trace(qemu, rom, flash, out, seconds, result, rom_zero_clear=False,
          rtc_power_approx=False, flash_writable=False, sdk_observer=None,
          icount_sleep="on", uart_timestamps=False, restart_trace=False,
          sdk_bb_sample=None, ant_init_approx=False, rf_init_word_approx=False,
          sdk_rf_init_word=None, pbus_word_approx=False, sdk_pbus_word=None,
          rf_init_field_approx=False, sdk_rf_init_field_word=None,
          mac_phy_control_approx=False, sdk_mac_phy_control=None,
          pbus_control_approx=False, sdk_pbus_control=None,
          pbus_transfer_approx=False, sdk_pbus_read_words=None,
          rf_i2c_host1_approx=False, dig_rx_control_approx=False,
          sdk_dig_rx_control=None, sdk_dig_rx_toggle=None,
          rf_i2c_channel_approx=False, rf_channel_control_approx=False,
          sdk_rf_channel_control=None, rf_i2c_pll_reset_approx=False):
    validate_rf_i2c_pll_reset_options(rf_i2c_pll_reset_approx,
                                     rf_i2c_host1_approx, rf_i2c_channel_approx)
    validate_rf_channel_control_options(rf_channel_control_approx, sdk_rf_channel_control)
    need(type(rf_i2c_channel_approx) is bool, "RF I2C channel approximation must be boolean")
    need(not rf_i2c_channel_approx or (rf_i2c_host1_approx is True and rtc_power_approx is True),
         "RF I2C channel requires explicit host1 and RTC power approximations")
    validate_dig_rx_options(dig_rx_control_approx, sdk_dig_rx_control,
                            sdk_dig_rx_toggle)
    need(type(rf_i2c_host1_approx) is bool, "RF I2C host1 approximation must be boolean")
    need(not rf_i2c_host1_approx or rtc_power_approx,
         "RF I2C host1 requires explicit RTC power approximation")
    need(icount_sleep in ("on", "off"), "Unsupported icount sleep profile")
    need(sdk_bb_sample is None or
         (type(sdk_bb_sample) is int and 0 <= sdk_bb_sample <= 0x1fff),
         "Synthetic SDK BB sample must fit 13 bits")
    need(type(ant_init_approx) is bool, "Antenna-init approximation must be boolean")
    need(type(rf_init_word_approx) is bool, "RF-init word approximation must be boolean")
    need(sdk_rf_init_word is None or
         (type(sdk_rf_init_word) is int and 0 <= sdk_rf_init_word <= 0xffffffff),
         "Synthetic SDK RF initial word must fit 32 bits")
    need(type(pbus_word_approx) is bool, "PBUS word approximation must be boolean")
    need(sdk_pbus_word is None or
         (type(sdk_pbus_word) is int and 0 <= sdk_pbus_word <= 0xffffffff),
         "Synthetic SDK PBUS initial word must fit 32 bits")
    need(type(rf_init_field_approx) is bool, "RF-init field approximation must be boolean")
    need(sdk_rf_init_field_word is None or
         (type(sdk_rf_init_field_word) is int and
          0 <= sdk_rf_init_field_word <= 0xffffffff),
         "Synthetic SDK RF-init field word must fit 32 bits")
    need(type(mac_phy_control_approx) is bool, "MAC/PHY approximation must be boolean")
    need(sdk_mac_phy_control is None or
         (type(sdk_mac_phy_control) is int and 0 <= sdk_mac_phy_control <= 0xffffffff),
         "Synthetic MAC/PHY control word must fit 32 bits")
    need(type(pbus_control_approx) is bool, "PBUS control approximation must be boolean")
    need(sdk_pbus_control is None or
         (type(sdk_pbus_control) is int and 0 <= sdk_pbus_control <= 0xffffffff),
         "Synthetic PBUS control word must fit 32 bits")
    validate_pbus_transfer_options(pbus_transfer_approx, sdk_pbus_read_words,
                                  pbus_control_approx, sdk_pbus_control,
                                  pbus_word_approx, sdk_pbus_word)
    uart = out / "uart.bin"
    log = out / "mmio.log"
    name = "esp8266-rom-trace-" + uuid.uuid4().hex
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(4)
        machine = "esp8266,rom-zero-clear=on" if rom_zero_clear else "esp8266"
        if rtc_power_approx:
            machine += ",rtc-power-approx=on"
        guest_flash = flash
        drive_mode = "readonly=on,"
        if flash_writable:
            machine += ",flash-writable=on"
            # Write only to this new result copy, never to the supplied input.
            guest_flash = out / "guest-flash.bin"
            shutil.copyfile(flash, guest_flash)
            drive_mode = ""
            result["guestFlashBeforeSHA256"] = digest(guest_flash)
        log_mask = "guest_errors,unimp,int"
        if restart_trace:
            # CPU exec records are address-filtered. Disable direct TB linking:
            # its EXEC linking records are unfiltered, and a chained entry can
            # otherwise escape an execution record. Guest instructions, clocks
            # and reset requests remain untouched.
            log_mask += ",exec,nochain"
        argv = [str(qemu), "-name", name, "-machine", machine,
                "-bios", str(rom), "-drive",
                "if=mtd,format=raw," + drive_mode +
                "file=" + guest_flash.as_posix(),
                "-accel", "tcg,thread=single", "-icount", "shift=3,sleep=" + icount_sleep,
                "-S", "-nic", "none", "-display", "none", "-monitor", "none",
                "-chardev", "file,id=uart0,path=" + uart.as_posix(),
                "-serial", "chardev:uart0", "-serial", "none",
                "-d", log_mask, "-D", str(log),
                "-qtest", "stdio", "-qtest-log", "none", "-qmp",
                "tcp:127.0.0.1:" + str(listener.getsockname()[1])]
        if restart_trace:
            argv += ["-dfilter", "0x40000080..0x40000080"]
            result["romEntryTraceEnabled"] = True
            result["qmpLifecycleEvents"] = []
        if uart_timestamps:
            argv += ["-global",
                     "driver=esp8266.uart,property=trace-timestamps,value=on"]
        if sdk_bb_sample is not None:
            argv += ["-global", "driver=esp8266.phy-config,"
                     "property=bb-sample-approx,value=on",
                     "-global", "driver=esp8266.phy-config,"
                     f"property=sdk-bb-sample,value={sdk_bb_sample}"]
        if ant_init_approx:
            argv += ["-global", "driver=esp8266.phy-config,"
                     "property=ant-init-approx,value=on"]
        if rf_init_word_approx:
            argv += ["-global", "driver=esp8266.phy-config,"
                     "property=rf-init-word-approx,value=on"]
        if sdk_rf_init_word is not None:
            argv += ["-global", "driver=esp8266.phy-config,"
                     f"property=sdk-rf-init-word,value={sdk_rf_init_word}"]
        if pbus_word_approx:
            argv += ["-global", "driver=esp8266.phy-config,"
                     "property=pbus-word-approx,value=on"]
        if sdk_pbus_word is not None:
            argv += ["-global", "driver=esp8266.phy-config,"
                     f"property=sdk-pbus-word,value={sdk_pbus_word}"]
        if rf_init_field_approx:
            argv += ["-global", "driver=esp8266.phy-config,"
                     "property=rf-init-field-approx,value=on"]
        if sdk_rf_init_field_word is not None:
            argv += ["-global", "driver=esp8266.phy-config,"
                     f"property=sdk-rf-init-field-word,value={sdk_rf_init_field_word}"]
        result["argv"] = argv
        if mac_phy_control_approx:
            argv += ["-global", "driver=esp8266.phy-config,"
                     "property=mac-phy-control-approx,value=on"]
        if sdk_mac_phy_control is not None:
            argv += ["-global", "driver=esp8266.phy-config,"
                     f"property=sdk-mac-phy-control,value={sdk_mac_phy_control}"]
        if pbus_control_approx:
            argv += ["-global", "driver=esp8266.phy-config,"
                     "property=pbus-control-approx,value=on"]
        if sdk_pbus_control is not None:
            argv += ["-global", "driver=esp8266.phy-config,"
                     f"property=sdk-pbus-control,value={sdk_pbus_control}"]
        if pbus_transfer_approx:
            argv += ["-global", "driver=esp8266.phy-config,"
                     "property=pbus-transfer-approx,value=on"]
        if sdk_pbus_read_words is not None:
            for index, value in enumerate(sdk_pbus_read_words):
                argv += ["-global", "driver=esp8266.phy-config,"
                         f"property=sdk-pbus-read-word{index},value={value}"]
        if rf_i2c_host1_approx:
            argv += ["-global", "driver=esp8266.sar,"
                     "property=rf-i2c-host1-approx,value=on"]
        if rf_i2c_channel_approx:
            argv += ["-global", "driver=esp8266.sar,"
                     "property=rf-i2c-channel-approx,value=on"]
        if rf_i2c_pll_reset_approx:
            argv += ["-global", "driver=esp8266.sar,"
                     "property=rf-i2c-pll-reset-approx,value=on"]
        if rf_channel_control_approx:
            argv += ["-global", "driver=esp8266.phy-config,"
                     "property=rf-channel-control-approx,value=on",
                     "-global", "driver=esp8266.phy-config,"
                     f"property=sdk-rf-channel-control,value={sdk_rf_channel_control}"]
        if dig_rx_control_approx:
            argv += ["-global", "driver=esp8266.phy-config,"
                     "property=dig-rx-control-approx,value=on",
                     "-global", "driver=esp8266.phy-config,"
                     f"property=sdk-dig-rx-control,value={sdk_dig_rx_control}",
                     "-global", "driver=esp8266.phy-config,"
                     f"property=sdk-dig-rx-toggle,value={sdk_dig_rx_toggle}"]
        result["tracePhase"] = "launch"
        vm = StoppedQTest(argv, out)
        vm.deadline = time.monotonic() + max(15, seconds + 10)
        quit_ok = False
        try:
            result["tracePhase"] = "attach"
            expected = int.from_bytes(rom.read_bytes()[0x80:0x84], "little")
            need(vm.read(0x40000080) == expected, "Loaded reset bytes differ")
            conn, _ = listener.accept()
            with conn, conn.makefile("rwb") as stream:
                if restart_trace:
                    stream = LifecycleStream(stream, result["qmpLifecycleEvents"])
                conn.settimeout(3)
                result["tracePhase"] = "handshake"
                need("QMP" in json.loads(stream.readline(65536)), "QMP greeting")
                qmp(stream, "qmp_capabilities")
                need(qmp(stream, "query-name")["name"] == name, "QMP owner")
                result["registersBefore"] = registers(stream)
                need(re.search(r"PC=40000080\b", result["registersBefore"]),
                     "CPU is not at the expected reset vector")
                if restart_trace:
                    result["qmpLifecycleEvents"].clear()
                result["tracePhase"] = "continue"
                qmp(stream, "cont")
                result["romExecutionStarted"] = True
                deadline = time.monotonic() + seconds
                result["stopReason"] = "declared-run-bound"
                result["tracePhase"] = "observe"
                while time.monotonic() < deadline:
                    need(vm.proc.poll() is None, "Guest exited during trace")
                    if sdk_observer and sdk_observer.poll(vm):
                        result["stopReason"] = getattr(
                            sdk_observer, "stop_reason", "second-sdk-greeting")
                        break
                    if log.exists() and log.stat().st_size >= 4 * 1024 * 1024:
                        result["stopReason"] = "log-stop-threshold"
                        break
                    time.sleep(0.01)
                result["tracePhase"] = "stop"
                qmp(stream, "stop")
                need(not qmp(stream, "query-status")["running"], "Guest stop")
                result["tracePhase"] = "inspect"
                result["registersAfter"] = registers(stream)
                if rf_i2c_host1_approx:
                    count = qmp(stream, "qom-get", path="/machine/soc/sar",
                                property="model-host1-completions")
                    need(type(count) is int and 0 <= count <= 0xffffffff,
                         "Invalid model host1 completion diagnostic")
                    result["modelRfI2cHost1Completions"] = count
                result["cacheControl"] = vm.read(0x3ff0000c)
                result["cacheAllocation"] = vm.read(0x3ff00024)
                # Read-only state after stop: distinguish a missed timer from
                # unsupported MMIO without modifying firmware or event state.
                result["rtcRegisters"] = {
                    f"0x{offset:02x}": vm.read(0x60000700 + offset)
                    for offset in (4, 8, 20, 24, 28, 32, 40)
                }
                result["spi0Registers"] = {
                    f"0x{offset:02x}": vm.read(0x60000200 + offset)
                    for offset in (0, 4, 8, 12, 16, 28, 32, 36, 48, 248)
                }
                result["spi0DataWords"] = {
                    f"0x{offset:02x}": vm.read(0x60000200 + offset)
                    for offset in (64, 68, 72, 76)
                }
                result["tracePhase"] = "quit"
                qmp(stream, "quit")
                quit_ok = vm.proc.wait(timeout=3) == 0
        except Exception as exc:
            result["traceFailure"] = dict(phase=result["tracePhase"],
                                         exception=type(exc).__name__)
            raise
        finally:
            result["tracePhase"] = "collect"
            vm.close(expected_exit=quit_ok)
            result.update(exitCode=vm.proc.returncode, qmpQuit=quit_ok,
                          eof=vm.eof.is_set(), controllerErrors=len(vm.errors))
            if restart_trace:
                result["qmpLifecycleCollected"] = quit_ok
        need(quit_ok and not vm.errors and vm.eof.is_set(), "Guest collection")
    if flash_writable:
        result["guestFlashAfterSHA256"] = digest(guest_flash)
        before, after = flash.read_bytes(), guest_flash.read_bytes()
        need(len(before) == len(after), "Guest changed flash image length")
        result["flashChangedSectors"] = [
            offset for offset in range(0, len(before), 4096)
            if before[offset:offset + 4096] != after[offset:offset + 4096]
        ]
    result.update(uartBytes=uart.stat().st_size, uartSHA256=digest(uart),
                  mmioLogBytes=log.stat().st_size, mmioLogSHA256=digest(log))
    text = log.read_text(errors="replace")
    addresses = Counter(re.findall(r"(?:addr |at )(0x[0-9a-fA-F]+)", text))
    result["mmioAddresses"] = addresses.most_common(32)
    result["firstMmioLines"] = text.splitlines()[:24]
    result["firstExceptionLines"] = [
        line for line in text.splitlines()
        if line.startswith("xtensa_cpu_do_interrupt(")
    ][:16]
    result["diagnosticCollected"] = True
    result["tracePhase"] = "complete"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("qemu", "rom", "flash", "out"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--seconds", type=float, default=0.2)
    parser.add_argument("--rom-zero-clear", action="store_true",
                        help="Explicit experimental SAR zero-write subset")
    parser.add_argument("--rtc-power-approx", action="store_true",
                        help="Our unverified RTC power-profile approximation")
    parser.add_argument("--flash-writable", action="store_true",
                        help="Allow writes only to a new output flash copy")
    args = parser.parse_args()
    if not 0 < args.seconds <= 2:
        parser.error("--seconds must be greater than zero and at most two")
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    result = {"diagnosticCollected": False, "romExecutionStarted": False,
              "sdkBootPassed": False, "runBoundSeconds": args.seconds,
              "logStopThresholdBytes": 4 * 1024 * 1024,
              "experimentalRomZeroClear": args.rom_zero_clear,
              "experimentalRtcPowerApprox": args.rtc_power_approx,
              "privateWritableFlash": args.flash_writable,
              "scope": "Offline ROM startup; no radio/physical devices"}
    try:
        need(args.rom.stat().st_size == 65536, "ROM must be exactly 64 KiB")
        result.update(romSHA256=digest(args.rom), flashSHA256=digest(args.flash))
        trace(args.qemu.resolve(), args.rom.resolve(), args.flash.resolve(),
              out, args.seconds, result, args.rom_zero_clear,
              args.rtc_power_approx, args.flash_writable)
    finally:
        (out / "report.json").write_text(json.dumps(result, indent=2) + "\n",
                                         encoding="utf-8")
        print(json.dumps(result))


if __name__ == "__main__":
    main()
