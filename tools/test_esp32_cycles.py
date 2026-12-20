#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Execute small LX6 ROMs to check ESP32 estimated-cycle execution."""
import argparse
import ctypes
import hashlib
import itertools
import json
from pathlib import Path
import struct
import statistics
import subprocess
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_esp32_clock_stall import (
    APP_CLK, APP_DONE, APP_STALL, DRAM, PERIOD, PRO_DONE, ROM_NAMES,
    PLL, RTC_CLK, TIMER0, need, qmp, run_machine, stub,
)


class Program:
    """24-bit LX6 instructions, little endian, reset vector at IROM + 0x400."""

    def __init__(self, **literals):
        self.code = bytearray(0x400)
        for name, value in literals.items():
            reg = int(name[1:])
            slot = reg * 4
            struct.pack_into("<I", self.code, slot, value)
            rel = (slot - ((len(self.code) + 3) & ~3)) // 4
            self.emit(1 | reg << 4 | (rel & 0xffff) << 8)  # L32R

    def emit(self, *instructions):
        for insn in instructions:
            self.code.extend(insn.to_bytes(3, "little"))

    def store(self, reg, word):
        self.emit(0x6202 | reg << 4 | word << 16)  # S32I to [a2 + 4 * word]

    def finish(self, app=False):
        self.store(4, int(app))
        self.emit(0x007000, 0xffff06)  # WAITI 0, J .
        return self.code


def edges():
    p = Program(a2=DRAM, a4=PRO_DONE, a6=0xfffffffc, a8=0, a9=2)
    # WSR CCOUNT = -4, compare at zero, sample at -2, -1 and 0.
    p.emit(0x13ea60, 0x13f080, 0x03e2a0, 0x03e2b0, 0x03e2c0, 0x03ea70)
    # Write compare equal to the current value (2). Next match is a wrap away.
    p.emit(0x13f090, 0x03e2d0)
    for word, reg in enumerate((10, 11, 12, 7, 13), 1):
        p.store(reg, word)
    return p.finish()


def check_edges(vm, stream, result):
    vm.write(PERIOD, 2)
    vm.write(RTC_CLK, PLL)
    words = mailbox(vm, stream, [PRO_DONE], 6)
    # CCOMPARE1 and 2 still have their reset compare value of zero.
    other = (1 << 15) | (1 << 16)
    need(words[1:] == [0, 0, TIMER0 | other, 1, other],
         f"240 MHz compare edge {words}")
    result["edges"] = words[1:]


def sleep_irq(busy=False, compare=4096):
    p = Program(a2=DRAM, a4=PRO_DONE, a6=0, a8=compare, a9=TIMER0)
    p.emit(0x13e660, 0x13e490, 0x13ea60, 0x13f080)
    if busy:
        p.emit(*([0x01c332] * 4200))
    p.emit(0x007000, 0xffff06)
    # Kernel level 1 vector. The first RSR must see the match itself.
    handler = (0x03ea70, 0x016272, 0x006242, 0xffff06)
    for i, insn in enumerate(handler):
        off = 0x300 + 3 * i
        p.code[off:off + 3] = insn.to_bytes(3, "little")
    return p.code


def check_sleep(vm, stream, result):
    words = mailbox(vm, stream, [PRO_DONE], 2)
    need(words[1] == 4096, f"WAITI/IRQ delivery {words}")
    result["wake"] = words[1]


def check_busy(vm, stream, result):
    release(vm)
    check_sleep(vm, stream, result)


def snapshot(stream):
    return [qmp(stream, "qom-get", path="/machine", property="cycle-" + prop)
            for prop in ("ticks", "ns")]


def check_realtime(vm, stream, result):
    start = time.perf_counter()
    qmp(stream, "cont")
    time.sleep(.015)
    qmp(stream, "stop")
    first = time.perf_counter() - start
    paused = snapshot(stream)
    need(0 < paused[0] < 4000000 and paused[1] == paused[0] * 25,
         f"paced 40 MHz idle {paused}")
    time.sleep(.06)
    need(paused == snapshot(stream), "clock advanced during stop")
    start = time.perf_counter()
    words = mailbox(vm, stream, [PRO_DONE], 2)
    host = first + time.perf_counter() - start
    need(words[1] == 4000000 and host >= .099, f"paced IRQ {words}, {host}")
    result.update(paced_s=host, wake=words[1])


def atomic(app):
    marker = APP_DONE if app else PRO_DONE
    p = Program(a2=DRAM, a4=marker, a6=0, a7=marker, a8=0x15)
    p.emit(0x136380)  # WSR ATOMCTL, allow compare/exchange in bypass memory
    p.emit(0x130c60, 0x04e242)  # WSR SCOMPARE1, S32C1I at DRAM + 16
    p.store(4, 2 + int(app))
    p.emit(0x03ea80)
    p.store(8, 5 + int(app))
    p.store(7, int(app))
    p.emit(0x007000, 0xffff06)
    return p.code


def check_atomic(vm, stream, result):
    release(vm)
    words = mailbox(vm, stream, [PRO_DONE, APP_DONE], 7)
    # One winner, loser observes the winning store. Both immediately attempt
    # stores to the same DRAM bank. Only the second incurs a one-cycle stall.
    # The last L32R feeds the immediately following WSR (+1 load-use cycle).
    need(words[2:] == [0, PRO_DONE, PRO_DONE, 10, 11], f"shared memory {words}")
    result["atomic"] = words[2:]
    result["work"] = words[2:]


def narrow_alias(app, byte_offset, app_first):
    """Publish two subword stores, then inspect the same word from both cores."""
    p = Program(a2=DRAM, a3=0xc5 if app else 0x8123, a4=APP_DONE if app else PRO_DONE,
                a5=DRAM + 64)
    if app != app_first:
        p.emit(*([0x0020f0] * 3))
    # APP writes one byte. PRO writes the low halfword. After the release
    # each side must see both writes in issue order, including the sign bit.
    p.emit(0x004532 | byte_offset << 16 if app else 0x005532)
    p.emit(0x0020c0, 0x00f242 | (10 + app) << 16)  # MEMW, S32RI
    p.emit(0x00b2c2 | (11 - app) << 16, 0xff9c16)  # L32AI, BEQZ a12
    p.emit(0x00b572, 0x009582, 0x010592, 0x03eaa0)  # L32AI, L16SI, L8UI, CCOUNT
    for i, reg in enumerate((7, 8, 9, 10)):
        p.store(reg, 2 + 4 * app + i)
    return p.finish(app)


def check_narrow(expected):
    def check(vm, stream, result):
        vm.write(DRAM + 64, 0x12345678)
        release(vm)
        words = mailbox(vm, stream, [PRO_DONE, APP_DONE], 12)
        values = [expected, expected | 0xffff0000, (expected >> 8) & 255]
        need(words[2:5] == words[6:9] == values and words[10:] == words[:2] and
             vm.read(DRAM + 64) == expected, f"subword ordering {words}")
        result["work"] = words[2:]
    return check


TIMG = 0x3ff5f000
FRC1 = 0x3ff47020


def peripherals():
    p = Program(a2=DRAM, a4=PRO_DONE, a5=PLL, a6=RTC_CLK, a7=TIMG + 0x70,
                a8=FRC1, a9=0)
    # Three cycles per peripheral access. LACT uses APB/2 and FRC1 uses APB.
    p.emit(*([0x0020f0] * 33), 0x046792, 0x0227a2)  # UPDATE at cycle 40
    p.emit(0x0020f0, 0x0020f0, 0x006652)             # PLL at cycle 48
    p.emit(*([0x0020f0] * 141), 0x046792, 0x0227b2)  # UPDATE at cycle 192
    p.emit(*([0x0020f0] * 10), 0x006692)             # XTAL at cycle 208
    p.emit(*([0x0020f0] * 37), 0x046792, 0x0227c2)   # UPDATE at cycle 248
    p.emit(0x0128d2)                                 # FRC1 at cycle 254
    for word, reg in enumerate((10, 11, 12, 13), 1):
        p.store(reg, word)
    return p.finish()


def check_peripherals(vm, stream, result):
    vm.write(PERIOD, 1)
    vm.write(RTC_CLK, 0)
    vm.write(TIMG + 0x84, 82)
    vm.write(TIMG + 0x70, 0xc0004c00)
    vm.write(FRC1 + 8, 0x80)
    words = mailbox(vm, stream, [PRO_DONE], 5)
    need(words[1:] == [20, 60, 84, 174], f"APB rebase {words}")
    need(vm.read(TIMG + 0x9c) & 8, "LACT alarm")
    result["peripheral"] = words[1:]


def dependencies():
    p = Program(a2=DRAM, a4=PRO_DONE, a5=7)
    p.emit(0x03ea60, 0xc23450, 0x823350, 0x01c332, 0x03ea70)
    # RSR, QUOU a3,a4,a5, MULL a3,a3,a5, dependent ADDI, RSR.
    for word, reg in enumerate((6, 7, 3), 1):
        p.store(reg, word)
    # Keep the reset probe runnable. With both cores asleep after a system
    # reset, idle time can leap straight to the rearmed boot watchdog and
    # execute the reset vector again while the host is reading the mailbox.
    p.store(4, 0)
    p.emit(0xffff06)
    return p.code


def check_reset(vm, stream, result):
    for attempt in range(2):
        if attempt:
            vm.write(DRAM, 0)
            qmp(stream, "system_reset")
        words = mailbox(vm, stream, [PRO_DONE], 4)
        need(words[2] - words[1] == 12 and words[3] == PRO_DONE // 7 * 7 + 1,
             f"divider, multiply or reset {words}")
    result["dependency_cycles"] = words[2] - words[1]


def check_normal(vm, stream, result):
    release(vm)
    words = mailbox(vm, stream, [PRO_DONE, APP_DONE], 2)
    result["normal"] = words


def timing_classes(app):
    """Exercise all ten lx6-estimate-v1 classes on each guest core."""
    p = Program(a2=DRAM, a3=27 if app else 13, a4=APP_DONE if app else PRO_DONE,
                a5=7, a8=0x40200000 if app else 0x3fc00000, a9=0x40000600,
                a10=DRAM + 256 + int(app) * 32768, a11=1)
    p.emit(0x13e0b0, 0x002010)  # WSR CPENABLE, RSYNC
    p.emit(0x03ea60, 0x0020c0, 0x002000, 0x002010, 0x002030)  # MEMW, I/R/DSYNC
    p.emit(0x03ea70, 0xfa8850, 0x0a8880, 0xfa8840)  # WFR, ADD.S, RFR
    p.emit(0x03eac0, 0x0009c0)  # CALLX0 a9
    p.emit(0x03ead0, 0x006a32, 0x002ab2)  # S32I, L32I in separate banks
    p.emit(0xc23b50, 0x823350, 0x01c332, 0x03eae0)  # QUOU, MULL, ADDI
    for word, reg in enumerate((6, 7, 12, 13, 14, 8, 11, 3), 2 + 8 * int(app)):
        p.store(reg, word)
    p.finish(app)
    p.code.extend(bytes(0x600 - len(p.code)))
    p.emit(0x01c332, 0x000080)  # ADDI a3, a3, 1, RET
    return p.code


def check_classes(vm, stream, result):
    release(vm)
    words = mailbox(vm, stream, [PRO_DONE, APP_DONE], 18)
    for core, start in enumerate((2, 10)):
        stamps = words[start:start + 5]
        elapsed = [b - a for a, b in zip(stamps, stamps[1:])]
        # Each interval includes one RSR.CCOUNT. Four barriers, three FPU
        # operations, a taken call and return around ADDI, then a dependent
        # chain with load-use and multiply-use stalls of one cycle each.
        need(elapsed == [9, 7, 8, 15], f"core {core} class timing {stamps}")
        value = 28 if core else 14
        need(words[start + 5:start + 8] ==
             [0x40a00000 if core else 0x40400000, value, value + 1],
             f"core {core} class results {words}")
    result["work"] = words[2:]


WIDTH = 256

# Assembled with xtensa-esp32-elf-as, no transform. Each block saves the
# initial accumulator in a14, restores it through MIN/MAX, then increments
# its low 15 bits. Every allowed register encoding occurs at least once.
MIXED = (
    (0x0020f0, 3),  # nop
    (0xf03d, 2),    # nop.n
    (0x85a0c2, 3),  # movi a12, 133
    (0x3d0c, 2),    # movi.n a13, 3
    (0x03ed, 2),    # mov.n a14, a3
    (0x8033c0, 3),  # add a3, a3, a12
    (0x33da, 2),    # add.n a3, a3, a13
    (0xf9c332, 3),  # addi a3, a3, -7
    (0x334b, 2),    # addi.n a3, a3, 4
    (0x01d332, 3),  # addmi a3, a3, 256
    (0x903380, 3),  # addx2 a3, a3, a8
    (0xa03390, 3),  # addx4 a3, a3, a9
    (0xb03380, 3),  # addx8 a3, a3, a8
    (0xc03390, 3),  # sub a3, a3, a9
    (0xd03380, 3),  # subx2 a3, a3, a8
    (0xe03390, 3),  # subx4 a3, a3, a9
    (0xf03380, 3),  # subx8 a3, a3, a8
    (0x603030, 3),  # neg a3, a3
    (0x603130, 3),  # abs a3, a3
    (0x1033b0, 3),  # and a3, a3, a11
    (0x203380, 3),  # or a3, a3, a8
    (0x3033c0, 3),  # xor a3, a3, a12
    (0x4333b0, 3),  # min a3, a3, a11
    (0x5333e0, 3),  # max a3, a3, a14
    (0x6333b0, 3),  # minu a3, a3, a11
    (0x733380, 3),  # maxu a3, a3, a8
    (0x833890, 3),  # moveqz a3, a8, a9
    (0x9339a0, 3),  # movnez a3, a9, a10
    (0xa33ca0, 3),  # movltz a3, a12, a10
    (0xb339b0, 3),  # movgez a3, a9, a11
    (0x1133b0, 3),  # slli a3, a3, 5
    (0x413130, 3),  # srli a3, a3, 1
    (0x213230, 3),  # srai a3, a3, 2
    (0xe43230, 3),  # extui a3, a3, 2, 15
    (0x331b, 2),    # addi.n a3, a3, 1
)
MIXED_BLOCKS = 7


def mixed_program(app, repeat):
    p = Program(a2=DRAM, a3=4 + int(app), a4=APP_DONE if app else PRO_DONE,
                a5=repeat, a8=3, a9=1, a10=0, a11=0xffffffff)
    p.emit(0x03ea60)
    start = len(p.code)
    for instruction, size in MIXED * MIXED_BLOCKS:
        p.code.extend(instruction.to_bytes(size, "little"))
    p.emit(0xffc552)
    return finish_loop(p, app, start)


def arithmetic(app, repeat, memory):
    p = Program(a2=DRAM, a3=int(app), a4=APP_DONE if app else PRO_DONE,
                a5=repeat)
    p.emit(0x03ea60)  # RSR a6, CCOUNT
    start = len(p.code)
    if memory:
        # Separate words on a shared bank. L32I, ADDI, S32I, ADDI.
        offset = (8 + int(app)) << 16
        p.emit(offset | 0x2232, 0x01c332, offset | 0x6232, 0xffc552)
    else:
        p.emit(*([0x01c332] * WIDTH), 0xffc552)  # ADDI a3,+1 and ADDI a5,-1
    return finish_loop(p, app, start)


def density_memory(app, repeat, same_word=False, branch="bnez", app_first=False,
                   store=True, stagger=False):
    # The encoded displacement is nonzero. TCG and preflight must agree on
    # its scale. Use identical instructions for both bank and address tests.
    addr = DRAM + 64 + (0x8000 if app and not same_word else 0)
    initial, step, opcode = {
        "bnez": (repeat, -1, 0x556),
        "bltz": (-repeat, 1, 0x596),
        "bgez": (repeat - 1, -1, 0x5d6),
        "beqz": (-1, 1, 0x516),  # first test zero, second nonzero
    }[branch]
    p = Program(a2=DRAM, a4=APP_DONE if app else PRO_DONE, a5=initial & 0xffffffff,
                a8=addr - 4)
    p.emit(0x03ea60)
    if app_first and not app:
        p.emit(0x0020f0)
    if stagger and app:
        # APP reads one cycle after PRO stores. Its own store is in slot
        # seven, immediately before PRO reads again in the next iteration.
        p.emit(*([0x0020f0] * 4))
    start = len(p.code)
    # Use distinct increments on a shared word so a store reordering is
    # visible in both the accumulator sequence and the final DRAM value.
    inc = 0x2b if same_word and app else 0x1b
    p.code.extend((0x38, 0x18, inc, 0x33))  # L32I.N, ADDI.N
    if store:
        p.code.extend((0x39, 0x18))  # S32I.N
    else:
        p.emit(0x0020f0)  # NOP keeps the same issue pattern for a reader.
    p.emit(((step & 255) << 16) | 0xc552)
    return finish_loop(p, app, start, opcode)


def memory_irq(app, shared=False, compare=37):
    p = Program(a2=DRAM, a4=APP_DONE if app else PRO_DONE, a5=2048, a6=0,
                a8=compare, a9=TIMER0, a10=DRAM + 64 + int(app and not shared) * 0x8000)
    p.emit(0x13e660, 0x13e490, 0x13ea60, 0x13f080)
    start = len(p.code)
    p.emit(0x002a32, 0x02c332 if app and shared else 0x01c332, 0x006a32, 0xffc552)
    p.emit(0x556 | ((start - len(p.code) - 4) & 0xfff) << 12, 0xffff06)
    # An IRQ due at the fifth store must see the fourth stored value, but
    # the increment has already retired. Capture both cores independently.
    handler = (0x03ea70, 0x026272, 0x046232, 0x006242, 0xffff06)
    for i, op in enumerate(handler):
        if 1 <= i <= 3:
            op += int(app) << 16
        off = 0x300 + i * 3
        p.code[off:off + 3] = op.to_bytes(3, "little")
    return p.code


def check_memory_irq(vm, stream, result):
    release(vm)
    words = mailbox(vm, stream, [PRO_DONE, APP_DONE], 6)
    result["work"] = words[2:] + [vm.read(DRAM + 64 + i * 0x8000)
                                  for i in range(2)]
    need(result["work"] == [37, 37, 5, 5, 4, 4], f"memory IRQ {result}")


def word_irq(compare):
    def check(vm, stream, result):
        release(vm)
        words = mailbox(vm, stream, [PRO_DONE, APP_DONE], 6)
        result["work"] = words[2:] + [vm.read(DRAM + 64)]
        # The fifth PRO and APP stores issue on adjacent cycles. An IRQ
        # on each edge distinguishes both stores from their source values.
        expected = {37: [9, 8, 8], 38: [9, 10, 9], 39: [9, 10, 10]}
        need(result["work"] == [compare, compare] + expected[compare],
             f"IRQ at shared word {compare} {result['work']}")
    return check


def peripheral_read(app):
    p = Program(a2=DRAM, a4=APP_DONE if app else PRO_DONE,
                a8=FRC1 + 4 - int(app) * 0x20)
    p.emit(0x03ea60, 0x002832, 0x01c332, 0x03ea70)
    p.store(7, 2 + int(app))
    p.store(3, 4 + int(app))
    return p.finish(app)


def check_io(vm, stream, result):
    release(vm)
    result["work"] = mailbox(vm, stream, [PRO_DONE, APP_DONE], 6)[2:]
    need(result["work"] == [9, 9, 1, 1], f"MMIO serialization {result}")


def dynamic_address(app):
    # L32I changes its own base register. Both resulting pointers alias.
    p = Program(a2=DRAM, a3=11 + int(app), a4=APP_DONE if app else PRO_DONE,
                a8=DRAM + 64 + 0x8000 * int(app))
    p.emit(0x002882, 0x006832, 0x03ea70)
    p.store(7, 2 + int(app))
    return p.finish(app)


def check_dynamic(vm, stream, result):
    for addr in (DRAM + 64, DRAM + 64 + 0x8000):
        vm.write(addr, DRAM + 128)
    release(vm)
    words = mailbox(vm, stream, [PRO_DONE, APP_DONE], 4)
    result["work"] = words[2:] + [vm.read(DRAM + 128)]
    need(result["work"] == [8, 9, 12], f"changed address {result}")


def finish_loop(p, app, start, opcode=0x556):
    need(len(p.code) + 4 - start <= 2048, "BNEZ range")
    p.emit(opcode | ((start - len(p.code) - 4) & 0xfff) << 12)
    p.emit(0x03ea70)
    for word, reg in enumerate((6, 7, 3), 5 if app else 2):
        p.store(reg, word)
    return p.finish(app)


def cpu_seconds(vm, tids):
    """Sample only this VM's vCPUs when Windows exposes thread accounting."""
    if sys.platform != "win32":
        return []
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.OpenThread.restype = ctypes.c_void_p
    values = []
    for tid in tids:
        handle = ctypes.c_void_p(kernel.OpenThread(0x0800, False, tid))
        if not handle:
            raise ctypes.WinError(ctypes.get_last_error())
        try:
            need(kernel.GetProcessIdOfThread(handle) == vm.proc.pid, "vCPU owner")
            times = [ctypes.c_uint64() for _ in range(4)]
            if not kernel.GetThreadTimes(handle, *(ctypes.byref(t) for t in times)):
                raise ctypes.WinError(ctypes.get_last_error())
            values.append((times[2].value + times[3].value) / 1e7)
        finally:
            kernel.CloseHandle(handle)
    return values


SHARED_WRITERS = {"alias": (True, True), "reverse": (True, True),
                  "stagger": (True, True),
                  "readers": (False, False), "pro-writes": (True, False),
                  "app-writes": (False, True)}


def benchmark(repeat, name, pauses=False):
    def check(vm, stream, result):
        seed = 23 if name in ("readers", "pro-writes", "app-writes") else 0
        if seed:
            vm.write(DRAM + 64, seed)
        release(vm)
        if pauses:
            pause_workers(stream)
        cpus = sorted(qmp(stream, "query-cpus-fast"), key=lambda c: c["cpu-index"])
        tids = list(dict.fromkeys(c["thread-id"] for c in cpus))
        before = cpu_seconds(vm, tids)
        start = time.perf_counter()
        words = mailbox(vm, stream, [PRO_DONE, APP_DONE], 8)
        result["host_s"] = time.perf_counter() - start
        after = cpu_seconds(vm, tids)
        result["cpu_s"] = [b - a for a, b in zip(before, after)]
        result["work"] = words[2:]
        # Each taken BNEZ costs two extra cycles. Both cores start together.
        if name == "mixed":
            end = 8 + repeat * (len(MIXED) * MIXED_BLOCKS + 4) - 1
            accumulators = [4, 5]
            for _ in range(MIXED_BLOCKS * repeat):
                accumulators = [(max(v, 3) & 0x7fff) + 1 for v in accumulators]
            expected = [8, end, accumulators[0], 8, end, accumulators[1]]
        elif name == "banks" or name in SHARED_WRITERS:
            end = 4 + repeat * 8 - 1
            if name == "banks":
                expected = [4, end, repeat, 4, end, repeat]
                final = repeat
            elif name == "stagger":
                final = repeat * 3
                expected = [4, end, final - 2, 4, end + 4, final]
            else:
                # Both loads precede both potential stores. The last writer
                # contributes its increment to the next iteration's input.
                pro, app = SHARED_WRITERS[name]
                reverse = name == "reverse"
                step = 2 if app and not reverse else int(pro)
                prior = seed + step * (repeat - 1)
                expected = [4, end + reverse, prior + 1,
                            4, end + (not reverse), prior + 2]
                final = seed + step * repeat
            need(vm.read(DRAM + 64) == final and
                 vm.read(DRAM + 64 + 0x8000) == (repeat if name == "banks" else 0),
                 "compact memory or alias result")
        elif name == "dram":
            # Five instructions, a load-use bubble and a taken branch (+2).
            # The APP core loses the initial same-cycle bank arbitration.
            end = 4 + repeat * 8 - 1
            expected = [4, end, repeat, 4, end + 1, repeat]
            need([vm.read(DRAM + 4 * i) for i in (8, 9)] == [repeat, repeat],
                 "shared bank results")
        else:
            end = 4 + repeat * (WIDTH + 4) - 1
            expected = [4, end, WIDTH * repeat, 4, end, WIDTH * repeat + 1]
        need(words[2:] == expected, f"arithmetic or timeline {words}")

    return check


def pause_workers(stream):
    for delay in (.002, .004, .003):
        qmp(stream, "cont")
        time.sleep(delay)
        qmp(stream, "stop")
        stopped = snapshot(stream)
        time.sleep(.003)
        need(snapshot(stream) == stopped, "worker moved after stop")


def check_stops(vm, stream, result):
    release(vm)
    pause_workers(stream)
    words = mailbox(vm, stream, [PRO_DONE, APP_DONE], 8)
    need(words[2:] == [4, 266243, 262144, 4, 266243, 262145],
         f"interrupted grant {words}")
    result["resumes"] = 3


def mailbox(vm, stream, markers, count):
    qmp(stream, "cont")
    end = time.monotonic() + 8
    while time.monotonic() < end:
        if all(vm.read(DRAM + 4 * i) == m for i, m in enumerate(markers)):
            break
        time.sleep(.002)
    qmp(stream, "stop")
    need(not qmp(stream, "query-status")["running"], "stop failed")
    words = [vm.read(DRAM + 4 * i) for i in range(count)]
    need(words[:len(markers)] == markers, f"guest markers {words}")
    return words


def release(vm):
    vm.write(APP_CLK, 1)
    vm.write(APP_STALL, 1)
    vm.write(APP_STALL, 0)


def check_clocks(vm, stream, result):
    vm.write(APP_CLK, 0)
    vm.write(APP_STALL, 1)
    vm.write(APP_STALL, 0)
    vm.write(PERIOD, 1)
    vm.write(RTC_CLK, 0)
    words = mailbox(vm, stream, [PRO_DONE], 10)
    result["clock"] = words
    _, app, early, before, after, late, irq, back, pending, cleared = words
    need(app == 0, "APP ran while gated")
    need(before == 1028 and after - before == 5 and late - after == 770
         and back - late == 7, f"clock or frequency transition {words}")
    need(not early & TIMER0 and irq & TIMER0, f"compare IRQ {words}")
    need(pending & TIMER0 and not cleared & TIMER0, f"IRQ acknowledge {words}")
    release(vm)
    mailbox(vm, stream, [PRO_DONE, APP_DONE], 2)


def run_case(qemu, folder, mode, roms, case, realtime=False, reference=False,
             counters=4):
    folder.mkdir()
    for name, code in zip(ROM_NAMES, roms):
        (folder / name).write_bytes(code)
    result = {"mode": mode}

    def check(vm, stream, result):
        cpus = qmp(stream, "query-cpus-fast")
        result["threads"] = len({c["thread-id"] for c in cpus})
        need(len(cpus) == 2 and result["threads"] == (1 if mode == "single" else 2),
             "vCPU thread assignment")
        case(vm, stream, result)
        if case != check_normal and counters >= 2:
            for key, prop in (("paired", "paired-insns"), ("memory", "memory-pairs"),
                              ("ordered", "ordered-groups"),
                              ("handoffs", "handoffs")):
                result[key] = qmp(stream, "qom-get", path="/machine",
                                  property="cycle-" + prop)
            if counters >= 3:
                result["interleaved"] = qmp(stream, "qom-get", path="/machine",
                                            property="cycle-interleaved-groups")
            if counters >= 4:
                for key in ("solo-insns", "solo-grants"):
                    result[key] = qmp(stream, "qom-get", path="/machine",
                                      property="cycle-" + key)

    options = ",cycle-timing=on" + (",cycle-realtime=on" if realtime else "")
    if case == check_normal:
        options = ""
    accel = "tcg,thread=" + mode
    if reference:
        accel += ",one-insn-per-tb=on"
    run_machine(qemu, folder, folder, result, ["-accel", accel], check, options)
    if reference:
        need(result["paired"] == result["memory"] == result["ordered"] ==
             result["interleaved"] == result["solo-insns"] ==
             result["solo-grants"] == 0, "reference was batched")
    print(json.dumps(result), flush=True)
    return result


def programs(name, repeat):
    if name == "mixed":
        return [mixed_program(i, repeat) for i in (False, True)]
    if name == "banks" or name in SHARED_WRITERS:
        return [density_memory(i, repeat, name != "banks", app_first=name == "reverse",
                               store=name == "banks" or SHARED_WRITERS[name][i],
                               stagger=name == "stagger")
                for i in (False, True)]
    return [arithmetic(i, repeat, name == "dram") for i in (False, True)]


def solo_widths():
    # Eight literals keep all three loop bodies aligned. Leave EXCM so
    # the hardware back edges really execute. Seed the high sign bits.
    p = Program(a2=DRAM, a3=0x81828384, a4=PRO_DONE, a5=3, a6=4, a8=DRAM + 64,
                a7=0, a12=0)
    p.emit(0x13e670, 0x002010)  # WSR.PS, RSYNC
    p.code.extend(b"\x3d\xf0")
    p.emit(0x03eaf0, 0x014832, 0x015832, 0x010892, 0x0118a2, 0x0198b2,
           0x404400, 0x81c330, 0x400600, 0xb1d030, 0x91e030, 0x401600,
           0xa13300, 0x402600)  # byte/halfword and SAR operations
    for word, reg in enumerate((9, 10, 11, 12, 13, 14, 3), 2):
        p.store(reg, word)
    p.emit(0x00a032, 0x028576, 0x01c332)  # MOVI 0, LOOP, ADDI 1
    for loop, add in ((0x029576, 0x02c332), (0x02a576, 0x04c332)):
        p.code.extend(b"\x3d\xf0")
        p.emit(loop, add)  # LOOPNEZ and LOOPGTZ
    p.emit(0x096232, 0x03eae0, 0x0a62f2, 0x0b62e2)
    return p.finish()


def check_widths(vm, stream, result):
    words = mailbox(vm, stream, [PRO_DONE], 12)
    result["work"] = words[2:] + [vm.read(DRAM + 64)]
    need(words[2:10] == [0x84, 0x8384, 0xffff8384, 0x48182838, 0xf8182838,
                          0x08182838, 0x18283840, 21] and
         result["work"][-1] == 0x83848400, f"solo widths {words}")


def indirect_jumps():
    p = Program(a2=DRAM, a3=0, a4=PRO_DONE, a7=0, a0=0, a9=0)
    p.emit(0x03ea60)
    for slot, op in ((7, b"\xa0\x07\x00"), (0, b"\x80\x00\x00"),
                     (9, b"\x0d\xf0")):
        if slot == 9:
            p.code.extend(b"\x0d\x09")  # MOV.N a0, a9
        p.code.extend(op)
        p.emit(0x7fc332)  # Poison fall-through.
        struct.pack_into("<I", p.code, slot * 4, 0x40000000 + len(p.code))
        p.emit(0x01c332)
    p.emit(0x03ea70)
    for word, reg in enumerate((6, 7, 3), 2):
        p.store(reg, word)
    return p.finish()


def check_jumps(vm, stream, result):
    words = mailbox(vm, stream, [PRO_DONE], 5)
    result["work"] = words[2:]
    need(words[3] - words[2] == 14 and words[4] == 3, f"indirect jumps {words}")


def fault_after_prefix():
    p = Program(a2=DRAM, a3=0, a4=PRO_DONE, a6=0)
    p.emit(0x13e660, 0x002010, 0x03ea60)  # WSR.PS, RSYNC, RSR.CCOUNT
    p.emit(*([0x01c332] * 32), 0xffffff)
    handler = (0x03ea70, 0x03e880, 0x016262, 0x026272, 0x036232, 0x046282,
               0x006242, 0xffff06)
    for i, op in enumerate(handler):
        off = 0x300 + i * 3
        p.code[off:off + 3] = op.to_bytes(3, "little")
    return p.code


def check_fault_prefix(vm, stream, result):
    words = mailbox(vm, stream, [PRO_DONE], 5)
    result["work"] = words[1:]
    need(words[2] - words[1] == 36 and words[3:] == [32, 0],
         f"retired prefix, fault cost or cause {words}")


def sleeping_pro(compare):
    # Wake PRO while APP is updating one word. Sample that word before
    # writing the mailbox, so a late timer is visible even with correct PC.
    p = Program(a2=DRAM, a4=PRO_DONE, a6=0, a8=compare, a9=TIMER0, a10=DRAM + 64)
    p.emit(0x13e660, 0x13e490, 0x13ea60, 0x13f080, 0x007000, 0xffff06)
    handler = (0x03ea70, 0x002a32, 0x026272, 0x036232, 0x006242, 0x007000, 0xffff06)
    for i, op in enumerate(handler):
        off = 0x300 + i * 3
        p.code[off:off + 3] = op.to_bytes(3, "little")
    return p.code


def check_waking_peer(compare):
    def check(vm, stream, result):
        release(vm)
        words = mailbox(vm, stream, [PRO_DONE, APP_DONE], 8)
        final = vm.read(DRAM + 64)
        need(words[2] == compare and 0 < words[3] < final == 514,
             f"peer wake or memory order {words} {final}")
        result["work"] = words[2:] + [final]
    return check


def check_solo(qemu, out):
    def single_core(app, name):
        def check(vm, stream, result):
            release(vm)
            markers = [0, APP_DONE] if app else [PRO_DONE]
            words = mailbox(vm, stream, markers, 8)
            at = 5 if app else 2
            result["work"] = words[at:at + 3]
            if name == "mixed":
                need(result["work"] == [8, 8 + 17 * (len(MIXED) * MIXED_BLOCKS + 4) - 1,
                                        4 + app + MIXED_BLOCKS * 17], "solo arithmetic")
            else:
                result["work"].append(vm.read(DRAM + 64))
                need(result["work"] == [4, 4 + 17 * 8 - 1, 17 * (1 + app),
                                        17 * (1 + app)], "solo DRAM")
        return check

    idle = Program()
    idle.emit(0x007000, 0xffff06)
    cases = [("solo-widths", [solo_widths(), idle.code], check_widths),
             ("solo-jumps", [indirect_jumps(), idle.code], check_jumps),
             ("solo-fault", [fault_after_prefix(), idle.code], check_fault_prefix)]
    for app in (False, True):
        for name in ("mixed", "alias"):
            roms = programs(name, 17)
            roms[not app] = idle.code
            cases.append((f"solo-{name}-{int(app)}", roms, single_core(app, name)))
    for edge in (255, 256, 257, 383, 384, 385, 1023, 1024, 1025):
        cases.append((f"wake-{edge}", [sleeping_pro(edge), density_memory(True, 257, True)],
                      check_waking_peer(edge)))
    for name, roms, check in cases:
        ref = run_case(qemu, out / (name + "-ref"), "single", roms, check,
                       reference=True)
        for mode in ("single", "multi"):
            run = run_case(qemu, out / (name + "-" + mode), mode, roms, check)
            need(run["work"] == ref["work"], name + " solo timeline diverged")
            need(run["solo-insns"] >= 10, name + " skipped solo path")
            if mode == "multi" and name == "solo-mixed-1":
                need(run["handoffs"] < 100, "one APP dispatch per instruction")


def check_grants(qemu, out):
    fixtures = {"dynamic": (dynamic_address, check_dynamic),
                "classes": (timing_classes, check_classes),
                "atomic": (atomic, check_atomic),
                "io": (peripheral_read, check_io),
                "irq": (memory_irq, check_memory_irq)}
    narrow = {"byte-last": (1, False, 0x1234c523),
              "half-last": (1, True, 0x12348123),
              "different-bytes": (2, False, 0x12c58123)}
    branches = ("bltz", "bgez", "beqz")
    edges = {f"word-irq-{t}": t for t in (37, 38, 39)}
    for name in ("mixed", "dram", "banks", *SHARED_WRITERS, *fixtures,
                 *narrow, *branches, *edges):
        if name in narrow:
            offset, first, expected = narrow[name]
            roms = [narrow_alias(i, offset, first) for i in (False, True)]
            check = check_narrow(expected)
        elif name in edges:
            roms = [memory_irq(i, True, edges[name]) for i in (False, True)]
            check = word_irq(edges[name])
        elif name in fixtures:
            generator, check = fixtures[name]
            roms = [generator(i) for i in (False, True)]
        elif name in branches:
            count = 2 if name == "beqz" else 13
            roms = [density_memory(i, count, branch=name) for i in (False, True)]
            check = benchmark(count, "banks")
        else:
            roms, check = programs(name, 11), benchmark(11, name)
        ref = run_case(qemu, out / (name + "-ref"), "single", roms, check,
                       reference=True)
        for mode in ("single", "multi"):
            run = run_case(qemu, out / (name + "-" + mode), mode, roms, check)
            need(run["work"] == ref["work"], name + " diverged from single step")
            expected_memory = name in ("dram", "banks", "irq", "classes", *branches)
            need(bool(run["memory"]) == expected_memory,
                 f"incorrect memory path for {name}")
            if name in SHARED_WRITERS or name in edges:
                need(run["ordered"] > 0, name + " skipped ordered access")
                need(bool(run["interleaved"]) == (mode == "multi"),
                     name + " wrong shared-word path")
            else:
                need(not run["interleaved"], name + " unexpected word interleaving")
    for mode in ("single", "multi"):
        run_case(qemu, out / ("word-stops-" + mode), mode, programs("alias", 32768),
                 benchmark(32768, "alias", pauses=True))


def compare_memory(previous, candidate, out, loops, samples, shared=False):
    """Rotate matched builds and worker counts on identical guest images."""
    binaries = {"previous": previous, "candidate": candidate}
    report = {"sha256": {k: hashlib.sha256(v.read_bytes()).hexdigest()
                         for k, v in binaries.items()}, "loops": loops}
    need(len(set(report["sha256"].values())) == 2, "identical builds")
    arms = {"previous": (previous, "multi", 2 if shared else 1),
            "candidate": (candidate, "multi", 3)}
    if shared:
        arms["single"] = (candidate, "single", 3)
    orders = list(itertools.permutations(arms))
    report["order"] = [orders[i % len(orders)] for i in range(samples)]
    for name in SHARED_WRITERS if shared else ("dram", "alias"):
        roms = programs(name, loops)
        times = {k: [] for k in arms}
        cpu = {k: [] for k in arms}
        handoffs = {k: [] for k in arms}
        interleaved = []
        expected = None
        for sample, order in enumerate(report["order"]):
            for key in order:
                exe, mode, counters = arms[key]
                work = run_case(exe, out / f"{name}-{key}-{sample}", mode,
                                roms, benchmark(loops, name), counters=counters)
                if expected is None:
                    expected = work["work"]
                need(work["work"] == expected, name + " changed guest output")
                times[key].append(work["host_s"])
                if shared:
                    need(not work["memory"], name + " marked disjoint")
                    handoffs[key].append(work["handoffs"])
                    cpu[key].append(work["cpu_s"])
                    if key == "candidate":
                        interleaved.append(work["interleaved"])
                        if loops >= 256:
                            need(work["interleaved"] and work["handoffs"] < loops,
                                 name + " failed to amortize worker dispatch")
        medians = {k: statistics.median(v) for k, v in times.items()}
        report[name] = dict(words=expected, samples_s=times, median_s=medians,
                            ratio=medians["previous"] / medians["candidate"])
        if shared:
            report[name].update(cpu_s=cpu, handoffs=handoffs, interleaved=interleaved,
                                single_ratio=medians["single"] / medians["candidate"])
    need(all(hashlib.sha256(v.read_bytes()).hexdigest() == report["sha256"][k]
             for k, v in binaries.items()), "comparison executable changed")
    (out / "report.json").write_text(json.dumps(report, indent=2), encoding="utf8")
    print(json.dumps(report))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--qemu", required=True, type=Path)
    compare = parser.add_mutually_exclusive_group()
    compare.add_argument("--previous-qemu", type=Path,
                         help="only compare multi-thread DRAM time with an older build")
    compare.add_argument("--compare-word", type=Path, metavar="PREVIOUS_QEMU",
                         help="compare shared-word cases against single and the prior "
                              "two-thread emulator with cycle-handoffs counters")
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--samples", type=int, choices=range(1, 12), default=1)
    parser.add_argument("--loops", type=int, default=64)
    parser.add_argument("--memory-loops", type=int,
                        help="longer samples for the short memory loops")
    args = parser.parse_args()
    need(1 <= args.loops <= 16384, "loop range")
    if args.memory_loops is None:
        args.memory_loops = args.loops
    need(1 <= args.memory_loops <= 131072, "memory loop range")
    qemu = args.qemu.resolve(strict=True)
    out = args.out.resolve()
    out.mkdir(parents=True)
    need(not any(Path(n).exists() for n in ROM_NAMES), "ROM shadow")
    previous = args.previous_qemu or args.compare_word
    if previous:
        compare_memory(previous.resolve(strict=True), qemu, out,
                       args.memory_loops, args.samples, bool(args.compare_word))
        return
    incompatible = subprocess.run(
        [qemu, "-machine", "esp32,cycle-timing=on", "-accel", "tcg,thread=single",
         "-icount", "shift=0", "-smp", "2", "-display", "none", "-nic", "none"],
        capture_output=True, timeout=5, check=False)
    need(incompatible.returncode != 0 and b"cycle-timing requires" in
         incompatible.stderr, "icount must be rejected")
    for mode in ("single", "multi"):
        parent = out / mode
        parent.mkdir()
        run_case(qemu, parent / "normal", mode,
                 [stub(False), stub(True)], check_normal)
        run_case(qemu, parent / "clock", mode,
                 [stub(False, 1400), stub(True)], check_clocks)
        run_case(qemu, parent / "edges", mode, [edges(), stub(True)], check_edges)
        run_case(qemu, parent / "sleep", mode, [sleep_irq(), stub(True)], check_sleep)
        busy = run_case(qemu, parent / "busy", mode,
                        [sleep_irq(True)] * 2, check_busy)
        need(busy["paired"] > 0, "IRQ did not interrupt paired work")
        run_case(qemu, parent / "timers", mode,
                 [peripherals(), stub(True)], check_peripherals)
        run_case(qemu, parent / "reset", mode,
                 [dependencies(), stub(True)], check_reset)
        run_case(qemu, parent / "paced", mode,
                 [sleep_irq(compare=4000000), stub(True)], check_realtime, True)
        run_case(qemu, parent / "stops", mode,
                 [arithmetic(i, 1024, False) for i in (False, True)], check_stops)

    check_grants(qemu, out)
    check_solo(qemu, out)
    report = dict(sha256=hashlib.sha256(qemu.read_bytes()).hexdigest(),
                  loops=args.loops, hz=40000000)
    for name in ("alu", "mixed", "dram", "banks", "alias"):
        loops = args.loops if name in ("alu", "mixed") else args.memory_loops
        samples = {"single": [], "multi": []}
        cpu = {"single": [], "multi": []}
        handoffs = []
        grants = []
        ordered = []
        roms = programs(name, loops)
        expected = None
        for sample in range(args.samples):
            for mode in list(samples)[::(-1 if sample % 2 else 1)]:
                work = run_case(qemu, out / mode / f"{name}-{sample}", mode,
                                roms, benchmark(loops, name))
                if expected is None:
                    expected = work["work"]
                need(work["work"] == expected, name + " differs between runs")
                if name == "mixed":
                    need(work["paired"] >= len(MIXED) * MIXED_BLOCKS * loops,
                         "incomplete register coverage")
                elif name in ("dram", "banks") and loops > 2:
                    need(work["memory"] > 0, "no shared-memory grants")
                    if loops >= 256 and mode == "multi":
                        need(work["handoffs"] < loops,
                             "loop synchronization was not amortized")
                elif name == "alias":
                    need(work["memory"] == 0, "conflicting writes were paired")
                    if loops >= 256 and mode == "multi":
                        need(work["interleaved"] and work["handoffs"] < loops,
                             "shared-word dispatch count")
                elif name == "alu":
                    need(work["paired"] > 0, "no register grants")
                samples[mode].append(work["host_s"])
                cpu[mode].append(work["cpu_s"])
                if mode == "multi":
                    handoffs.append(work["handoffs"])
                    grants.append(work["memory"])
                    ordered.append(work["ordered"])
        medians = {mode: statistics.median(t) for mode, t in samples.items()}
        report[name] = dict(loops=loops, samples_s=samples, median_s=medians, cpu_s=cpu,
                            ratio=medians["single"] / medians["multi"],
                            words=expected, paired=work["paired"],
                            handoffs=handoffs, memory_grants=grants,
                            ordered_groups=ordered)
    (out / "report.json").write_text(json.dumps(report, indent=2), encoding="utf8")
    print(json.dumps(report))


if __name__ == "__main__":
    main()
