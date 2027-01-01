#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Collect one offline official SDK station startup or complete panic prefix.

Uses separately supplied local ROM/firmware, a fresh private Flash copy and
no host NIC or radio. A clean diagnostic is not Wi-Fi initialization,
association, DHCP or packet acceptance. QMP event/deadline/closure gates stay
unchanged; stop at the first complete panic backtrace instead of collecting
an avoidable reboot backlog.
"""

import argparse
import json
from pathlib import Path
import re

from test_esp32_idf6_compat import need
from trace_esp8266_rom_boot import (trace, validate_pbus_transfer_options,
                                    validate_dig_rx_options,
                                    validate_rf_channel_control_options,
                                    validate_rf_i2c_pll_reset_options)

MAX_PREFIX_BYTES = 4 * 1024 * 1024
SDK_BB_SAMPLE_MAX = 0x1fff  # Bound SDK function extracts bits28:16.


def read_prefix(path):
    if not path.exists():
        return ""
    with path.open("rb") as stream:
        data = stream.read(MAX_PREFIX_BYTES + 1)
    need(len(data) <= MAX_PREFIX_BYTES, "Station prefix exceeded bound")
    return data.decode("ascii", errors="replace")


class PanicObserver:
    stop_reason = "first-complete-sdk-panic-prefix"

    def __init__(self, uart):
        self.uart = uart

    def poll(self, vm):
        text = read_prefix(self.uart)
        first = text.find("Guru Meditation Error:")
        return first >= 0 and bool(re.search(
            r"(?m)^Backtrace:[^\n]*\n", text[first:]))


def diagnose(qemu, rom, flash, out, seconds=10, sdk_bb_sample=None,
             ant_init_approx=False, rf_init_word_approx=False,
             sdk_rf_init_word=None, pbus_word_approx=False, sdk_pbus_word=None,
             rf_init_field_approx=False, sdk_rf_init_field_word=None,
             mac_phy_control_approx=False, sdk_mac_phy_control=None,
             pbus_control_approx=False, sdk_pbus_control=None,
             pbus_transfer_approx=False, sdk_pbus_read_words=None,
             rf_i2c_host1_approx=False, dig_rx_control_approx=False,
             sdk_dig_rx_control=None, sdk_dig_rx_toggle=None,
             rf_i2c_channel_approx=False, rf_channel_control_approx=False,
             sdk_rf_channel_control=None, rf_i2c_pll_reset_approx=False):
    need(1 <= seconds <= 10, "Station observation bound")
    validate_rf_i2c_pll_reset_options(rf_i2c_pll_reset_approx,
                                     rf_i2c_host1_approx, rf_i2c_channel_approx)
    validate_rf_channel_control_options(rf_channel_control_approx, sdk_rf_channel_control)
    need(type(rf_i2c_channel_approx) is bool, "RF I2C channel approximation must be boolean")
    need(not rf_i2c_channel_approx or rf_i2c_host1_approx is True,
         "RF I2C channel requires explicit host1 approximation")
    validate_dig_rx_options(dig_rx_control_approx, sdk_dig_rx_control,
                            sdk_dig_rx_toggle)
    need(type(rf_i2c_host1_approx) is bool, "RF I2C host1 approximation must be boolean")
    need(sdk_bb_sample is None or
         (type(sdk_bb_sample) is int and 0 <= sdk_bb_sample <= SDK_BB_SAMPLE_MAX),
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
    out.mkdir(parents=True, exist_ok=False)
    result = dict(diagnosticCollected=False, diagnosticPassed=False,
                  example="official unmodified SDK station",
                  runBoundSeconds=seconds, logStopThresholdBytes=MAX_PREFIX_BYTES,
                  guestCodePatched=False, realCredentialsUsed=False,
                  syntheticSdkBbSampleProvided=sdk_bb_sample is not None,
                  sdkBbSample=sdk_bb_sample, physicalBbSampleQualified=False,
                  experimentalAntInitApprox=ant_init_approx,
                  physicalAntennaBehaviorQualified=False,
                  experimentalRfInitWordApprox=rf_init_word_approx,
                  physicalRfControlQualified=False,
                  syntheticRfInitWordProvided=sdk_rf_init_word is not None,
                  sdkRfInitWord=sdk_rf_init_word,
                  experimentalPbusWordApprox=pbus_word_approx,
                  syntheticPbusWordProvided=sdk_pbus_word is not None,
                  sdkPbusWord=sdk_pbus_word, physicalPbusBehaviorQualified=False,
                  experimentalRfInitFieldApprox=rf_init_field_approx,
                  syntheticRfInitFieldWordProvided=sdk_rf_init_field_word is not None,
                  sdkRfInitFieldWord=sdk_rf_init_field_word,
                  physicalRfInitFieldBehaviorQualified=False,
                  experimentalMacPhyControlApprox=mac_phy_control_approx,
                  syntheticMacPhyControlProvided=sdk_mac_phy_control is not None,
                  sdkMacPhyControl=sdk_mac_phy_control,
                  physicalMacPhyControlQualified=False,
                  experimentalPbusControlApprox=pbus_control_approx,
                  syntheticPbusControlProvided=sdk_pbus_control is not None,
                  sdkPbusControl=sdk_pbus_control,
                  physicalPbusControlQualified=False,
                  experimentalPbusTransferApprox=pbus_transfer_approx,
                  syntheticPbusReadWordsProvided=sdk_pbus_read_words is not None,
                  sdkPbusReadWords=(list(sdk_pbus_read_words)
                                    if sdk_pbus_read_words is not None else None),
                  pbusWindowMirroringAssumed=pbus_transfer_approx,
                  physicalPbusTransferQualified=False,
                  pbusTransferTimingQualified=False,
                  experimentalRfI2cHost1Approx=rf_i2c_host1_approx,
                  physicalRfI2cHost1Qualified=False,
                  rfI2cHost1TimingQualified=False,
                  experimentalRfI2cChannelApprox=rf_i2c_channel_approx,
                  experimentalRfI2cPllResetApprox=rf_i2c_pll_reset_approx,
                  physicalRfPllResetQualified=False,
                  rfPllResetTimingQualified=False,
                  physicalRfChannelQualified=False,
                  rfChannelTimingQualified=False,
                  experimentalRfChannelControlApprox=rf_channel_control_approx,
                  syntheticRfChannelControlProvided=sdk_rf_channel_control is not None,
                  sdkRfChannelControl=sdk_rf_channel_control,
                  physicalRfChannelControlQualified=False,
                  rfChannelControlResetQualified=False,
                  experimentalDigRxControlApprox=dig_rx_control_approx,
                  sdkDigRxControl=sdk_dig_rx_control,
                  sdkDigRxToggle=sdk_dig_rx_toggle,
                  physicalDigRxBehaviorQualified=False,
                  networkFrontendImplemented=False, radioHardwareAccessed=False,
                  associationQualified=False, dhcpQualified=False,
                  packetExchangeQualified=False)
    observer = PanicObserver(out / "uart.bin")
    try:
        trace(qemu, rom, flash, out, seconds, result, True, True, True,
              sdk_observer=observer, icount_sleep="off", uart_timestamps=True,
              sdk_bb_sample=sdk_bb_sample, ant_init_approx=ant_init_approx,
              rf_init_word_approx=rf_init_word_approx,
              sdk_rf_init_word=sdk_rf_init_word,
              pbus_word_approx=pbus_word_approx, sdk_pbus_word=sdk_pbus_word,
              rf_init_field_approx=rf_init_field_approx,
              sdk_rf_init_field_word=sdk_rf_init_field_word,
              mac_phy_control_approx=mac_phy_control_approx,
              sdk_mac_phy_control=sdk_mac_phy_control,
              pbus_control_approx=pbus_control_approx,
              sdk_pbus_control=sdk_pbus_control,
              pbus_transfer_approx=pbus_transfer_approx,
              sdk_pbus_read_words=sdk_pbus_read_words,
              rf_i2c_host1_approx=rf_i2c_host1_approx,
              dig_rx_control_approx=dig_rx_control_approx,
              sdk_dig_rx_control=sdk_dig_rx_control,
              sdk_dig_rx_toggle=sdk_dig_rx_toggle,
              rf_i2c_channel_approx=rf_i2c_channel_approx,
              rf_i2c_pll_reset_approx=rf_i2c_pll_reset_approx,
              rf_channel_control_approx=rf_channel_control_approx,
              sdk_rf_channel_control=sdk_rf_channel_control)
    except Exception as exc:
        # Legacy controllerErrors counts its own transport errors only. Keep
        # that actual value; the failed phase/exception is a separate verdict.
        result["diagnosticFailure"] = dict(
            phase=result.get("traceFailure", {}).get(
                "phase", result.get("tracePhase", "trace")),
            exception=type(exc).__name__)
    try:
        uart = read_prefix(out / "uart.bin")
        log = read_prefix(out / "mmio.log")
        result.update(stationAppEntered="ESP_WIFI_MODE_STA" in uart,
                      stationInitFinished="wifi_init_sta finished." in uart,
                      sdkReportedIp=bool(re.search(r"got ip:", uart, re.I)),
                      sdkReportedConnection="connected to ap SSID:" in uart,
                      panicTextObserved="Guru Meditation Error:" in uart,
                      completePanicPrefixObserved=observer.poll(None))
        panic = uart.split("Guru Meditation Error:", 1)
        if len(panic) == 2:
            pc = re.search(r"\bPC\s*:\s*(0x[0-9a-fA-F]+)", panic[1])
            if pc:
                result["firstPanicPC"] = pc[1].lower()
        invalid = re.search(
            r"Invalid (read|write) at addr (0x[0-9a-fA-F]+), size (\d+)", log)
        if invalid:
            result["firstInvalidAccess"] = dict(
                operation=invalid[1], address=invalid[2].lower(),
                bytes=int(invalid[3]))
        result["diagnosticPassed"] = bool(
            result.get("diagnosticCollected") and not result.get("traceFailure")
            and not result.get("diagnosticFailure") and result.get("qmpQuit")
            and result.get("eof") and result.get("exitCode") == 0
            and result.get("controllerErrors") == 0)
    except Exception as exc:
        result["prefixFailure"] = dict(phase="prefix", exception=type(exc).__name__)
        result["diagnosticPassed"] = False
    finally:
        (out / "station-report.json").write_text(
            json.dumps(result, indent=2) + "\n", encoding="utf-8")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("qemu", "rom", "flash", "out"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--seconds", type=int, default=10)
    parser.add_argument("--sdk-bb-sample", type=lambda value: int(value, 0),
                        help="Opt into a synthetic 13-bit SDK BB input; "
                             "unknown physical meaning, no RF/ready model")
    parser.add_argument("--ant-init-approx", action="store_true",
                        help="Opt into the SDK antenna-startup word latches; "
                             "not antenna/RF/CCA behavior")
    parser.add_argument("--rf-init-word-approx", action="store_true",
                        help="Opt into the SDK 0x600005e8 word latch; "
                             "not RF calibration, readiness or clock behavior")
    parser.add_argument("--sdk-rf-init-word", type=lambda value: int(value, 0),
                        help="Explicit synthetic 32-bit initial RF word; "
                             "does not enable the profile or qualify hardware")
    parser.add_argument("--pbus-word-approx", action="store_true",
                        help="Opt into the SDK 0x600005a0 word latch; no busy completion or RF behavior")
    parser.add_argument("--sdk-pbus-word", type=lambda value: int(value, 0),
                        help="Explicit synthetic PBUS initial word, not a hardware reset value")
    parser.add_argument("--rf-init-field-approx", action="store_true",
                        help="Opt into the SDK 0x60000598 field-word latch; no hardware RF/clock model")
    parser.add_argument("--sdk-rf-init-field-word", type=lambda value: int(value, 0),
                        help="Explicit synthetic initial 0x60000598 word, not a hardware reset value")
    parser.add_argument("--mac-phy-control-approx", action="store_true",
                        help="Opt into the SDK clear-bit1/readback subset at 0x3ff20c70")
    parser.add_argument("--sdk-mac-phy-control", type=lambda value: int(value, 0),
                        help="Declared synthetic MAC/PHY initial input, not a physical reset value")
    parser.add_argument("--pbus-control-approx", action="store_true",
                        help="Opt into PBUS bit0 and companion bit27 software RMWs; no bus engine")
    parser.add_argument("--sdk-pbus-control", type=lambda value: int(value, 0),
                        help="Declared synthetic PBUS control input, not a physical reset value")
    parser.add_argument("--pbus-transfer-approx", action="store_true",
                        help="Opt into synchronous synthetic PBUS register-file transfers; no RF model")
    parser.add_argument("--rf-i2c-host1-approx", action="store_true",
                        help="Explicit synthetic internal-I2C host1 control-byte subset")
    parser.add_argument("--rf-i2c-channel-approx", action="store_true",
                        help="Explicit host1 channel byte/host0 SDM byte storage; no RF/calibration model")
    parser.add_argument("--rf-i2c-pll-reset-approx", action="store_true",
                        help="Explicit SDK/ROM host0 block0x63 reg1 fixed-write subset; no RF reset claim")
    parser.add_argument("--rf-channel-control-approx", action="store_true",
                        help="Explicit SDK bits20..23 set/clear/readback at 0x600005c8; no RF effects")
    parser.add_argument("--sdk-rf-channel-control", type=lambda value: int(value, 0),
                        help="Required synthetic initial word for the explicit profile, not a silicon reset value")
    parser.add_argument("--dig-rx-control-approx", action="store_true",
                        help="Explicit synthetic SDK receiver-control words; no RF effects")
    parser.add_argument("--sdk-dig-rx-control", type=lambda value: int(value, 0),
                        help="Declared synthetic 0x60009a2c input, not a silicon reset value")
    parser.add_argument("--sdk-dig-rx-toggle", type=lambda value: int(value, 0),
                        help="Declared synthetic 0x60009b60 input, not a silicon reset value")
    parser.add_argument("--sdk-pbus-read-words", nargs=5, type=lambda value: int(value, 0),
                        help="Five synthetic initial packed-window words; not physical calibration data")
    args = parser.parse_args()
    result = diagnose(args.qemu.resolve(strict=True), args.rom.resolve(strict=True),
                      args.flash.resolve(strict=True), args.out.resolve(), args.seconds,
                      sdk_bb_sample=args.sdk_bb_sample,
                      ant_init_approx=args.ant_init_approx,
                      rf_init_word_approx=args.rf_init_word_approx,
                      sdk_rf_init_word=args.sdk_rf_init_word,
                      pbus_word_approx=args.pbus_word_approx,
                      sdk_pbus_word=args.sdk_pbus_word,
                      rf_init_field_approx=args.rf_init_field_approx,
                      sdk_rf_init_field_word=args.sdk_rf_init_field_word,
                      mac_phy_control_approx=args.mac_phy_control_approx,
                      sdk_mac_phy_control=args.sdk_mac_phy_control,
                      pbus_control_approx=args.pbus_control_approx,
                      sdk_pbus_control=args.sdk_pbus_control,
                      pbus_transfer_approx=args.pbus_transfer_approx,
                      sdk_pbus_read_words=args.sdk_pbus_read_words,
                      rf_i2c_host1_approx=args.rf_i2c_host1_approx,
                      dig_rx_control_approx=args.dig_rx_control_approx,
                      sdk_dig_rx_control=args.sdk_dig_rx_control,
                      sdk_dig_rx_toggle=args.sdk_dig_rx_toggle,
                      rf_i2c_channel_approx=args.rf_i2c_channel_approx,
                      rf_i2c_pll_reset_approx=args.rf_i2c_pll_reset_approx,
                      rf_channel_control_approx=args.rf_channel_control_approx,
                      sdk_rf_channel_control=args.sdk_rf_channel_control)
    print(json.dumps({key: result.get(key) for key in
                     ("diagnosticPassed", "stopReason", "firstPanicPC",
                      "firstInvalidAccess", "stationInitFinished",
                      "diagnosticFailure", "prefixFailure")}))
    return 0 if result["diagnosticPassed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
