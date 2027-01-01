#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Annotate a complete local GNU objdump listing of the retained ESP8266 ROM.

This tool contains no ROM bytes, downloads nothing and executes no firmware.
The generated listing retains the input ROM's provenance/license boundary.
Use inspect_esp8266_rom.py to wrap the local ROM, then objdump -d -z on the ELF.
"""

import argparse
import hashlib
import json
from pathlib import Path
import re
import struct

from inspect_esp8266_rom import ROM_BASE, ROM_SIZE


# Reviewed purposes concern the cited accesses, not every path in each body.
REVIEWED = {
    "_ResetVector": "Reset entry; transfers control to _ResetHandler.",
    "_ResetHandler": "Initializes LX106 processor state before ROM startup.",
    "SelectSpiFunction": "Selects flash pin functions; reaches the unresolved SAR zero write.",
    "Cache_Read_Enable": "Configures flash mapping/cache allocation; see ESP8266 cache tests.",
    "Cache_Read_Disable": "Disables the flash instruction mapping/cache access.",
    "Enable_QMode": "Sets SPI CTRL.bit22 and requests two-byte WRSR value 0x0200 (SR2.QE).",
    "SPI_write_status": "Loads SPI RD_STATUS and starts dedicated flash status-write command.",
    "SPI_read_status": "Starts dedicated flash status-read command and retrieves the result.",
    "SPIRead": "Reads external flash into a caller buffer through the SPI frontend.",
    "rtc_get_reset_reason": "Reads RTC reset/wakeup state and the control bit21 latch.",
    "rtc_enter_sleep": "Entry path writes zero to RTC 0x60000710 before later sleep setup; physical bit effects unverified.",
    "rom_sar_init": "Reads RTC 0x60000710 and ORs bit25 before later indirect calls; SAR clock/enable meaning is a hypothesis.",
    "rom_phy_reset_req": "Leaf RMW clears RTC 0x60000710 bits26..29 and preserves bit25; resulting hardware reset effects unverified.",
    "rtc_set_sleep_mode": "Reads RTC counter, programs wake alarm/control; full power/sleep is unimplemented.",
    "rtc_intr_handler": "Reads RTC causes at 0x60000728, W1C at 0x60000724, disables at 0x60000720.",
    "ets_rtc_int_register": "Disables RTC enables 0..2, installs ISR3, clears causes, unmasks CPU IRQ3.",
    "rom_i2c_readReg": "Writes block/register to 0x60000d00+4*host_id, polls bit25, returns data bits23:16.",
    "rom_i2c_writeReg": "Packs block/register/data and write bit24 at 0x60000d00+4*host_id, polls bit25.",
    "rom_i2c_readReg_Mask": "Calls table offset144, shifts by lsb and masks the inclusive field width.",
    "rom_i2c_writeReg_Mask": "Reads via table offset144, preserves other bits and writes via offset152.",
    "rom_pbus_force_test": "Writes PBUS command 0x60000594, polls 0x600005a0 bit31 until clear, then clears command bit1; hardware timing/effects unverified.",
    "rom_pbus_debugmode": "Tests PBUS mode bit0 and MAC/PHY bit1, then sets companion 0x60009b08 bit27 and PBUS 0x60000594 bit0; RF handshaking is unqualified.",
    "rom_pbus_workmode": "Clears PBUS 0x60000594 bit0 and companion 0x60009b08 bit27 before an indirect callback; radio/power effects are unqualified.",
    "rom_pbus_rd": "Reads packed PBUS data starting at 0x600005a4; extracts a caller-selected nine-bit field. Not the 0x600005a0 status word.",
    "rom_set_noise_floor": "RMWs 0x60009b64 low9 bits and 0x60009b60 bits1/15/17; software sequence reviewed, physical noise-floor/calibration effects unqualified.",
    "rom_start_noisefloor": "RMWs 0x60009b64 low12 bits and ORs 0x28002 into 0x60009b60; preserves that word's SDK-toggled bit0. No RF or completion behavior established.",
}

PORTS = {
    0x3ff20c70: "SDK MAC/PHY software-control word: SDK clears bit1; ROM tests bit1; physical effects/reset value unknown",
    0x60000594: "PBUS mode/command word: mode bit0, strobe bit1, register bits4:2, nine-bit data bits13:5 and selector bits15:14; physical transfer effects unqualified",
    0x60009b08: "SDK/ROM companion: set-clear bit27 during PBUS mode RMW; existing SDK antenna field is 0x800; physical effects unknown",
    0x60009a2c: "SDK stop_dig_rx saves the word/clears bit19; start_dig_rx restores its saved argument; physical receiver meanings/reset value unknown",
    0x60009b60: "SDK start_dig_rx sets then clears bit0; ROM noise-floor helpers modify separate bits1/15/17; no automatic completion or physical reset claim",
    0x60009b64: "ROM noise-floor-named helpers RMW low9/12 fields; actual measurement/calibration behavior and reset state unqualified",
    0x60000598: "SDK chip_v6_rf_init field word: bits29:28 set to 1; no direct ROM binding established; opt-in software latch only",
    0x600005a0: "PBUS status/software word: ROM waits on bit31; SDK sets bits24..28 to 0x1c; busy transitions and physical field meanings unknown",
    0x600005a4: "PBUS packed read-data base: 32 SDK/ROM read selections alias fourteen nine-bit fields in five words; physical write mirroring is not established",
    0x3ff00000: "DPORT NMI enable: bit0 gates WDEV events to LX106 NMI14",
    0x3ff00004: "DPORT edge-source gates; implemented WDT bit0/FRC1 bit1",
    0x3ff0000c: "DPORT flash-cache mapping/flush control",
    0x3ff00014: "DPORT CPU clock selection: bit0 selects 80/160 MHz",
    0x3ff00024: "DPORT cache/IRAM allocation: bits4/3 control the two 16 KiB banks",
    0x3ff00050: "eFuse word0; model uses a synthetic chip identifier",
    0x3ff00054: "eFuse word1; model uses a synthetic chip identifier",
    0x3ff00058: "eFuse word2; chip/package fields (model subset)",
    0x3ff0005c: "eFuse word3; model value 0, not physical OTP data",
    0x3ff20c18: "WDEV event-enable mask, also used by SDK critical sections/panic",
    0x60000600: "FRC1 load register; also a ROM base pointer for RTC offsets+0x100",
    0x60000604: "FRC1 current count",
    0x60000608: "FRC1 divider/enable/interrupt control",
    0x6000060c: "FRC1 interrupt acknowledgement",
    0x60000620: "FRC2 load register",
    0x60000624: "FRC2 current count",
    0x60000628: "FRC2 divider/enable/interrupt control",
    0x6000062c: "FRC2 interrupt acknowledgement",
    0x60000630: "FRC2 alarm value",
    0x60000700: "RTC control; bit31 used for software reset, not implemented yet",
    0x60000704: "RTC absolute wake alarm; timed-comparator subset modeled",
    0x60000708: "RTC control bit20 wake request and bit21 latch; other fields unmodeled",
    0x60000710: "RTC analog/clock software word: ROM SAR init sets bit25; physical meaning/clock effects unverified",
    0x60000714: "RTC hardware reset cause",
    0x60000718: "RTC wakeup cause fields",
    0x6000071c: "RTC 32-bit counter on an independent virtual reference clock",
    0x60000720: "CORRECTED RTC interrupt ENABLE (ROM base+0x120)",
    0x60000724: "RTC interrupt CLEAR, W1C (ROM base+0x124)",
    0x60000728: "CORRECTED RTC interrupt STATUS (ROM base+0x128)",
    0x60000730: "RTC retained scratch0",
    0x60000734: "RTC retained scratch1",
    0x60000738: "RTC retained scratch2",
    0x6000073c: "RTC retained scratch3",
    0x60000740: "RTC analog/sleep profile; opt-in approximation, silicon behavior unresolved",
    0x60000744: "RTC baseband/sleep profile; opt-in approximation, silicon behavior unresolved",
    0x60000768: "RTC GPIO16 output bit0; manual-profile latch",
    0x60000774: "RTC GPIO16 output-enable bit0; gated by pad function1",
    0x6000078c: "RTC GPIO16 logical input; conservative readonly GPIO profile",
    0x60000790: "RTC GPIO16 configuration; manual profile0 only",
    0x600007a0: "RTC GPIO16 pad; GPIO function1/pulldown bit3 subset",
    0x60000800: "IOMUX configuration; includes flash clock selection",
    0x60000900: "Legacy watchdog control; modeled SDK mode0 interrupts then resets",
    0x60000904: "Watchdog first interval exponent; nominal 2^n * 0.8 ms",
    0x60000908: "Watchdog second interval exponent; nominal 2^n * 0.8 ms",
    0x60000914: "Watchdog feed; writing 0x73 restarts the first interval",
    0x60000d48: "SAR undocumented control: ROM zero write and later SDK bit0/bit1 sequences; physical effects unqualified",
    0x60000d00: "internal analog I2C host0 command/data, write bit24/busy bit25 (ROM-checked)",
    0x60000d04: "internal analog I2C host1 command/data (ROM host formula); SDK block0x62 control bytes, physical meanings unverified",
    0x60000d08: "internal analog I2C host2 command/data (ROM host address formula)",
    0x60000d10: "internal analog I2C host4 command/data; BBPLL uses reviewed SDK byte pairs",
    0x60000d40: "SDK clock profile RMW (word & ~0x0c)|8; physical fields unverified",
    0x60009d74: "PHY configuration word; only source-reviewed SDK helper values modeled",
}

# Register offsets are from the frozen official SDK headers and this model's
# reviewed frontend. Address identification does not assert timing/defaults.
for base, name in [(0x60000000, "UART0"), (0x60000f00, "UART1")]:
    for offset, field in {
        0x00: "FIFO data", 0x04: "raw interrupt status",
        0x08: "masked interrupt status", 0x0c: "interrupt enable",
        0x10: "W1C interrupt clear", 0x14: "clock divider",
        0x18: "autobaud control", 0x1c: "FIFO/status counts",
        0x20: "configuration0", 0x24: "configuration1",
    }.items():
        PORTS[base + offset] = f"{name} {field}"
for base, name in [(0x60000100, "SPI1"), (0x60000200, "SPI0/flash")]:
    for offset, field in {
        0x00: "command/start bits", 0x04: "address and dedicated-read length",
        0x08: "mode/status-width control", 0x0c: "control1",
        0x10: "read/write-status staging", 0x14: "control2 timing fields",
        0x18: "clock divider", 0x1c: "USER transaction phases",
        0x20: "USER1 address/dummy/data lengths", 0x24: "USER2 opcode/length",
        0x28: "write-status staging", 0x2c: "CS/pin configuration",
        0x30: "slave/status/interrupt fields",
    }.items():
        PORTS[base + offset] = f"{name} {field}"
    for index in range(16):
        PORTS[base + 0x40 + index * 4] = f"{name} data buffer W{index}"

REGIONS = [
    (0x3ffe8000, 0x40000000, "DRAM (includes ROM/SDK system data); not MMIO"),
    (0x40000000, 0x40010000, "mask ROM address/literal; not MMIO"),
    (0x40100000, 0x40110000, "IRAM, upper banks depend on cache allocation; not MMIO"),
    (0x40200000, 0x40400000, "flash instruction mapping, subject to cache controls; not MMIO"),
    (0x60000000, 0x60000080, "UART0; exact register depends on offset"),
    (0x60000100, 0x60000200, "SPI1 controller; exact register depends on offset"),
    (0x60000200, 0x60000300, "SPI0/flash controller; exact register depends on offset"),
    (0x60000300, 0x60000374, "GPIO0..15 register bank"),
    (0x60000700, 0x600007b8, "RTC bank; exact field/effect not established here"),
    (0x60000800, 0x60000844, "IOMUX/pad function configuration"),
    (0x60000d00, 0x60000d60, "internal analog I2C/SAR region; exact behavior requires chip evidence"),
    (0x60000f00, 0x60000f80, "UART1, TX-only on ESP8266"),
    (0x60001000, 0x60001400, "retained RTC RAM; not a peripheral command register"),
]

# Explicit access annotations were checked at real function boundaries.
ACCESSES = {
    0x40006842: ("read before replacing low9 field", 0x60009b64),
    0x4000684e: ("write preserved upper fields plus argument-derived low9 field", 0x60009b64),
    0x40006859: ("read before AND 0xfffd7ffd and OR 2; bit0 preserved", 0x60009b60),
    0x40006865: ("write bit1 set/bits15 and17 clear; no physical effect established", 0x60009b60),
    0x40006886: ("read before replacing low12 field", 0x60009b64),
    0x40006895: ("write preserved upper fields plus argument bits and 0x1a0", 0x60009b64),
    0x4000689e: ("read before OR 0x28002; bit0 preserved", 0x60009b60),
    0x400068a7: ("write bits1/15/17 set; no ready/calibration result established", 0x60009b60),
    0x40007392: ("read PBUS command before bit0 mode test", 0x60000594),
    0x4000739e: ("read base literal 0x3ff20a00 + 0x270 before bbci bit1", 0x3ff20c70),
    0x400073e3: ("read companion before OR bit27", 0x60009b08),
    0x400073ec: ("write companion preserving other fields and setting bit27", 0x60009b08),
    0x400073f5: ("read PBUS command before OR bit0", 0x60000594),
    0x40007400: ("write PBUS command with mode bit0 set", 0x60000594),
    0x40007658: ("read PBUS command before AND -2", 0x60000594),
    0x40007661: ("write PBUS command with mode bit0 cleared", 0x60000594),
    0x4000766a: ("read companion before AND 0xf7ffffff", 0x60009b08),
    0x4000767b: ("write companion preserving other fields and clearing bit27", 0x60009b08),
    0x40007493: ("read PBUS command before argument packing", 0x60000594),
    0x400074a5: ("write packed PBUS command", 0x60000594),
    0x400074ab: ("read status; following bgez exits only when bit31 is clear", 0x600005a0),
    0x400074b4: ("poll status; following bltz repeats while bit31 is set", 0x600005a0),
    0x400074bf: ("read command before clearing bit1", 0x60000594),
    0x400074c8: ("write command with bit1 cleared; physical effects unknown", 0x60000594),
    0x4000288c: ("write zero on rtc_enter_sleep entry", 0x60000710),
    0x40006749: ("read before rom_sar_init OR bit25", 0x60000710),
    0x4000675d: ("write original word OR 0x02000000", 0x60000710),
    0x4000780d: ("read before rom_phy_reset_req mask", 0x60000710),
    0x40007816: ("write original word AND 0xc3ffffff; preserves bit25", 0x60000710),
    0x400029f7: ("read", 0x60000728),
    0x40002a14: ("read", 0x60000724),
    0x40002a1d: ("write W1C", 0x60000724),
    0x40002a25: ("read enables", 0x60000720),
    0x40002a2e: ("disable cause bits0..2", 0x60000720),
    0x40002a4f: ("read enables", 0x60000720),
    0x40002a5b: ("disable cause bits0..2", 0x60000720),
    0x40002a6d: ("read", 0x60000724),
    0x40002a76: ("acknowledge cause bits0..2", 0x60000724),
}

# Unlike the fixed RTC accesses, these depend on the caller's host_id in a3.
I2C_ACCESSES = {
    0x40007279: "write read-command to 0x60000d00 + 4*host_id",
    0x4000727f: "read command/status at 0x60000d00 + 4*host_id; test busy bit25",
    0x40007288: "poll command/status at 0x60000d00 + 4*host_id; test busy bit25",
    0x40007293: "read completed data at 0x60000d00 + 4*host_id; extract bits23:16",
    0x400072f5: "write command/data plus bit24 to 0x60000d00 + 4*host_id",
    0x400072fb: "read command/status at 0x60000d00 + 4*host_id; test busy bit25",
    0x40007304: "poll command/status at 0x60000d00 + 4*host_id; test busy bit25",
}


def location(value):
    if value in PORTS:
        return PORTS[value]
    return next((name for start, stop, name in REGIONS
                 if start <= value < stop), None)


def purpose(name):
    if name in REVIEWED:
        return REVIEWED[name], "reviewed access subset"
    standard = {
        "memcpy": "Copy the requested number of memory bytes",
        "memmove": "Copy memory bytes allowing overlap",
        "memset": "Fill memory with a repeated byte value",
        "bzero": "Zero a memory range",
        "memcmp": "Compare two byte ranges",
        "strcmp": "Compare two zero-terminated strings",
        "strncmp": "Compare up to a bounded number of string bytes",
        "strcpy": "Copy a zero-terminated string",
        "strncpy": "Copy/pad a bounded string range",
        "strlen": "Return zero-terminated string length",
        "strstr": "Locate a substring",
        "printf": "Format and emit console output",
        "vprintf": "Format console output using a variadic argument list",
    }
    short_name = name.removeprefix("ets_")
    if short_name in standard:
        return standard[short_name] + "; body not reviewed", "name-derived only"
    if name.startswith(("ets_", "rtc_", "dtm_")):
        group = "ROM event/timer/console, RTC or sleep helper"
    elif name.startswith(("SPI", "Wait_SPI", "spi_")):
        group = "SPI flash helper"
    elif name.startswith(("Uart", "uart", "Rcv", "Send", "File", "Mem")):
        group = "UART, loader/message or memory helper"
    elif name.startswith(("rom_i2c", "phy_", "register_chipv", "ram_")):
        group = "internal analog/RF helper; no radio compatibility claim"
    elif name.startswith(("xthal", "xth_", "_")):
        group = "architecture/compiler/runtime helper or absolute linker symbol"
    else:
        group = "runtime/library helper or named data"
    return f"{group}: {name.replace('_', ' ')}; body not reviewed", "name-derived only"


def annotate(rom, symbol_text, listing):
    if len(rom) != ROM_SIZE:
        raise ValueError("ROM must contain exactly 65536 bytes")
    symbols = sorted((int(value, 16), name) for name, value in re.findall(
        r"PROVIDE\s*\(\s*(\w+)\s*=\s*(0x[0-9a-fA-F]+)\s*\)\s*;",
        symbol_text))
    by_address = {}
    for address, name in symbols:
        by_address.setdefault(address, []).append(name)
    rows = []
    covered = set()
    annotations = 0
    registers = {}
    reviewed_seen = set()
    for line in listing.splitlines():
        match = re.match(r"^\s*([0-9a-f]{8}):\s+([0-9a-f]+)\s+(\S+)(.*)", line)
        if not match:
            continue
        address, raw, opcode, operands = match.groups()
        address = int(address, 16)
        if not ROM_BASE <= address < ROM_BASE + ROM_SIZE:
            continue
        payload = bytes.fromhex(raw)[::-1]
        offset = address - ROM_BASE
        if rom[offset:offset + len(payload)] != payload:
            raise ValueError(f"Listing bytes do not match ROM at{address:#x}")
        span = set(range(offset, offset + len(payload)))
        if covered & span:
            raise ValueError("Overlapping disassembly rows")
        covered.update(span)
        if address in by_address:
            registers.clear()
            for name in by_address[address]:
                text, confidence = purpose(name)
                rows.extend(["", f"; SYMBOL {address:08x} {name}",
                             f"; {confidence}: {text}"])
        comment = None
        args = [part.strip() for part in operands.split(",")]
        destination = args[0] if args else ""
        known_value = None
        if opcode in ("movi", "movi.n") and len(args) == 2:
            known_value = int(args[1], 0) & 0xffffffff
        elif opcode in ("mov", "mov.n") and len(args) == 2:
            known_value = registers.get(args[1])
        if address in I2C_ACCESSES:
            reviewed_seen.add(address)
            comment = "REVIEWED " + I2C_ACCESSES[address]
        elif address in ACCESSES:
            reviewed_seen.add(address)
            action, target = ACCESSES[address]
            comment = f"REVIEWED {action} {target:#010x}: {PORTS[target]}"
        elif opcode == "l32r":
            literal = re.search(r",\s*([0-9a-f]{8})", operands)
            if literal:
                index = int(literal[1], 16) - ROM_BASE
                if 0 <= index <= len(rom) - 4:
                    value, = struct.unpack_from("<I", rom, index)
                    known_value = value
                    desc = location(value)
                    comment = f"literal[{index + ROM_BASE:#010x}]={value:#010x}"
                    if desc:
                        comment += f": {desc} (reference, not proof of an MMIO access)"
        if opcode.startswith(("l32i", "s32i", "l16ui", "s16i", "l8ui", "s8i")):
            if len(args) == 3 and args[1] in registers:
                target = (registers[args[1]] + int(args[2], 0)) & 0xffffffff
                desc = location(target)
                if desc and address not in ACCESSES:
                    comment = f"STATIC CANDIDATE address {target:#010x}: {desc}; path not proven"
        if re.fullmatch(r"a\d+", destination) and not opcode.startswith(
                ("s32i", "s16i", "s8i")):
            registers.pop(destination, None)
            if known_value is not None:
                registers[destination] = known_value
        if opcode.startswith(("b", "j", "call", "ret")) or opcode in ("ill", "excw"):
            registers.clear()
        if comment:
            annotations += 1
            rows.append("; " + comment)
        rows.append(line.rstrip())
    if covered != set(range(ROM_SIZE)):
        raise ValueError("Listing is incomplete; regenerate using objdump -d -z")
    if reviewed_seen != set(ACCESSES) | set(I2C_ACCESSES):
        raise ValueError("Listing lost a reviewed RTC/I2C instruction boundary")
    return symbols, rows, annotations


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ["rom", "symbols", "listing", "out"]:
        parser.add_argument("--" + option, type=Path, required=True)
    args = parser.parse_args()
    rom, symbols_raw, listing_raw = (args.rom.read_bytes(),
                                     args.symbols.read_bytes(),
                                     args.listing.read_bytes())
    symbols, rows, count = annotate(rom, symbols_raw.decode("ascii"),
                                   listing_raw.decode("utf-8"))
    args.out.mkdir()  # Refuse to overwrite an earlier research result.
    sha = lambda data: hashlib.sha256(data).hexdigest()
    heading = [
        "; ESP8266 mask ROM: complete byte-verified linear disassembly",
        f"; ROM SHA256 {sha(rom)}",
        f"; Symbols SHA256 {sha(symbols_raw)}",
        "; All 65536 input bytes are represented; no bytes are patched.",
        "; Linear decoding includes literals/strings/data and is not a control-flow proof.",
        "; Linker symbols have no function/data type; inferred purposes are marked.",
        "; Only REVIEWED comments assert a checked instruction/access contract.",
        "; Unknown/unreviewed bodies and silicon behavior remain explicitly unqualified.",
        "; Corrected RTC: 0x60000720=ENABLE, 0x60000724=CLEAR, 0x60000728=STATUS.",
        "; See docs/ESP8266_ROM.md and pc-bios/esp8266-rom-provenance.json.",
        "; No explicit blob license identified; this listing does not relicense the ROM.",
        "; Original SDK symbol-table conditions remain in esp8266-nonos-license.txt.",
        "", "; REGISTER/ADDRESS INDEX (bank membership does not prove behavior)",
    ]
    heading += [f"; {address:08x}: {desc}" for address, desc in sorted(PORTS.items())]
    content = "\n".join(heading + [""] + rows) + "\n"
    (args.out / "esp8266-rom.annotated.txt").write_text(
        content, encoding="utf-8", newline="\n")
    index = ["# ESP8266 ROM symbol and address index", "",
             "Complete official NONOS symbol table, including seven non-ROM absolute symbols.",
             "Types are unavailable. Name-derived descriptions are navigation aids, not reviewed behavior.",
             "See [provenance and limits](../ESP8266_ROM.md) and [full listing](esp8266-rom.annotated.txt).", "",
             "| Address | Symbol | Purpose / confidence |", "| --- | --- | --- |"]
    for address, name in symbols:
        desc, confidence = purpose(name)
        index.append(f"| `0x{address:08x}` | `{name}` | {desc} ({confidence}) |")
    (args.out / "esp8266-rom-functions.md").write_text(
        "\n".join(index) + "\n", encoding="utf-8", newline="\n")
    report = {"romSHA256": sha(rom), "symbolsSHA256": sha(symbols_raw),
              "inputListingSHA256": sha(listing_raw), "romBytesVerified": ROM_SIZE,
              "symbolCount": len(symbols), "symbolsInRom": sum(
                  ROM_BASE <= a < ROM_BASE + ROM_SIZE for a, _ in symbols),
              "reviewedSymbolDescriptions": len(REVIEWED),
              "reviewedAccesses": len(ACCESSES) + len(I2C_ACCESSES),
              "annotationCount": count,
              "romExecuted": False, "allFunctionsReviewed": False,
              "generatedFiles": {p.name: sha(p.read_bytes())
                                 for p in sorted(args.out.iterdir())}}
    (args.out / "esp8266-rom-annotations.json").write_text(
        json.dumps(report, indent=2) + "\n", encoding="utf-8", newline="\n")
    print(json.dumps(report))


if __name__ == "__main__":
    main()
