# SPDX-License-Identifier: GPL-2.0-or-later
"""Vendor-free fixtures for architectural and debugger breakpoint contracts."""

import struct

CORES = {
    # IRAM, DRAM, debug vector offset, debug level, EXCM level, data slots.
    "esp8266": (0x40100000, 0x3ffe8000, 0x10, 2, 1, 1),
    "esp32": (0x40080000, 0x3ffb0000, 0x280, 6, 3, 2),
    "esp32s3": (0x40370000, 0x3fc90000, 0x280, 6, 3, 2),
}
ENTRY, HANDLER, MAIN_POOL, HANDLER_POOL = 0x400, 0x800, 0x300, 0x700
DONE, INITIAL, FIRST, SECOND = 0xd06ed06e, 0x33445566, 0x11223344, 0x55667788
TARGET_OFFSET, OTHER_OFFSET = 0x100, 0x108
PS_USER, PS_EXCM = 0x20, 0x10
SR_PS, SR_VECBASE, SR_INTENABLE = 230, 231, 228
SR_DBREAKA, SR_DBREAKC = 144, 160
SR_IBREAKA, SR_IBREAKENABLE = 128, 96
SR_DEBUGCAUSE = 233
SR_EPC_LEVEL_BASE, SR_EPS_LEVEL_BASE = 176, 192
BREAK_SLOT_SHIFT = 8
STORE_BREAK, LOAD_BREAK, MATCH_EIGHT_BYTES = 1 << 31, 1 << 30, 0x38
CAUSE_DATA, CAUSE_INSTRUCTION = 4, 2


class Code:
    def __init__(self):
        self.data = bytearray(0xa00)
        self.pc, self.pool = ENTRY, MAIN_POOL

    def emit(self, opcode):
        if self.pc + 3 > len(self.data):
            raise ValueError("Executable fixture overflow")
        self.data[self.pc:self.pc + 3] = opcode.to_bytes(3, "little")
        self.pc += 3

    def literal(self, reg, value):
        limit = ENTRY if self.pool < ENTRY else HANDLER
        if self.pool + 4 > limit or self.pool >= self.pc:
            raise ValueError("Literal pool overlaps instructions")
        struct.pack_into("<I", self.data, self.pool, value)
        offset = (self.pool - ((self.pc + 3) & ~3)) // 4
        self.emit(1 | reg << 4 | (offset & 0xffff) << 8)
        self.pool += 4

    def wsr(self, special, reg):
        self.emit(0x130000 | special << 8 | reg << 4)

    def rsr(self, reg, special):
        self.emit(0x030000 | special << 8 | reg << 4)

    def store(self, reg, base, word=0):
        self.emit(0x6002 | reg << 4 | base << 8 | word << 16)

    def load(self, reg, base, word=0):
        self.emit(0x2002 | reg << 4 | base << 8 | word << 16)

    def jump(self, target):
        delta = target - (self.pc + 4)
        if not -(1 << 17) <= delta < 1 << 17:
            raise ValueError("Fixture jump out of range")
        self.emit(6 | (delta & 0x3ffff) << 6)


def fixture(model, operation, condition, slot=0):
    iram, dram, vector, debug, excm, slots = CORES[model]
    if operation not in ("store", "load", "instruction"):
        raise ValueError("Unknown breakpoint operation")
    if condition not in ("equal", "above", "below", "excm", "lower",
                          "reprogram", "remove", "gdb"):
        raise ValueError("Unknown breakpoint condition")
    if not 0 <= slot < slots or (operation == "instruction" and slot):
        raise ValueError("Unsupported breakpoint slot")
    if operation == "instruction" and condition not in ("equal", "below", "gdb"):
        raise ValueError("Unsupported instruction-break fixture")
    code = Code()
    code.literal(12, dram)  # Mailbox is independent of watched data.
    code.literal(13, dram + TARGET_OFFSET)
    code.literal(2, iram)
    code.wsr(SR_VECBASE, 2)
    code.literal(2, 0)
    code.wsr(SR_INTENABLE, 2)
    code.wsr(SR_IBREAKENABLE, 2)
    for index in range(slots):
        code.wsr(SR_DBREAKC + index, 2)
    code.literal(14, SECOND)

    is_instruction = operation == "instruction"
    is_gdb = condition == "gdb"
    masked = condition in ("equal", "above", "lower", "remove", "gdb")
    level = debug + 1 if condition == "above" else debug if masked else 0
    if condition in ("below", "reprogram"):
        level = debug - 1
    ps = PS_USER | level | (PS_EXCM if condition == "excm" else 0)
    code.literal(2, ps)
    code.wsr(SR_PS, 2)
    code.emit(0x002000)  # ISYNC

    instruction_literal = None
    if is_instruction and not is_gdb:
        instruction_literal = code.pool
        code.literal(2, 0)  # Patched below to the exact instruction address.
        code.wsr(SR_IBREAKA, 2)
        code.literal(2, 1)
        code.wsr(SR_IBREAKENABLE, 2)
    elif not is_gdb:
        address = dram + (OTHER_OFFSET if condition == "reprogram" else TARGET_OFFSET)
        code.literal(2, address)
        code.wsr(SR_DBREAKA + slot, 2)
        control = STORE_BREAK if operation == "store" else LOAD_BREAK
        code.literal(2, control | MATCH_EIGHT_BYTES)
        code.wsr(SR_DBREAKC + slot, 2)

    if condition in ("lower", "reprogram"):
        code.literal(14, FIRST)
        if operation == "store":
            code.store(14, 13)
        else:
            code.load(14, 13)
        code.store(14, 12, 6)
        code.rsr(2, SR_DEBUGCAUSE)
        code.store(2, 12, 7)
        if condition == "reprogram":
            code.wsr(SR_DBREAKA + slot, 13)
        code.literal(2, PS_USER | (debug - 1))
        code.wsr(SR_PS, 2)
        code.emit(0x002000)
        code.literal(14, SECOND)
    elif condition == "remove":
        code.literal(2, 0)
        code.wsr(SR_DBREAKC + slot, 2)
        code.literal(2, PS_USER | (debug - 1))
        code.wsr(SR_PS, 2)
        code.emit(0x002000)

    access = code.pc
    if is_instruction:
        code.emit(0x0020f0)  # NOP
    elif operation == "store":
        code.store(14, 13)
    else:
        code.load(14, 13)
    if instruction_literal is not None:
        struct.pack_into("<I", code.data, instruction_literal, iram + access)
    code.store(14, 12, 5)
    code.load(2, 13)
    code.store(2, 12, 8)
    code.rsr(2, SR_DEBUGCAUSE)
    code.store(2, 12, 9)
    code.literal(2, DONE)
    code.store(2, 12)
    code.jump(code.pc)

    code.pc, code.pool = HANDLER, HANDLER_POOL
    code.rsr(2, SR_DEBUGCAUSE)
    code.store(2, 12, 1)
    code.rsr(2, SR_EPC_LEVEL_BASE + debug)
    code.store(2, 12, 2)
    code.rsr(2, SR_EPS_LEVEL_BASE + debug)
    code.store(2, 12, 3)
    # This load must retire even for a retained load watchpoint: handler mask.
    code.load(2, 13)
    code.store(2, 12, 4)
    code.literal(2, 0)
    code.wsr(SR_IBREAKENABLE if is_instruction else SR_DBREAKC + slot, 2)
    code.emit(0x002010)  # RSYNC
    code.emit(0x003010 | debug << 8)  # RFI, retry the unchanged access.
    code.pc = vector
    code.jump(HANDLER)

    data = bytearray(0x200)
    struct.pack_into("<I", data, TARGET_OFFSET, INITIAL)
    struct.pack_into("<I", data, OTHER_OFFSET, INITIAL)
    code_offset = 0x100
    data_offset = code_offset + len(code.data)
    image = bytearray(data_offset + len(data))
    ident = b"\x7fELF\x01\x01\x01" + bytes(9)
    struct.pack_into("<16sHHIIIIIHHHHHH", image, 0, ident, 2, 94, 1,
                     iram + ENTRY, 52, 0, 0, 52, 32, 2, 0, 0, 0)
    struct.pack_into("<IIIIIIII", image, 52, 1, code_offset, iram, iram,
                     len(code.data), len(code.data), 5, 4)
    struct.pack_into("<IIIIIIII", image, 84, 1, data_offset, dram, dram,
                     len(data), len(data), 6, 4)
    image[code_offset:data_offset] = code.data
    image[data_offset:] = data
    eligible = not is_gdb and condition in ("below", "excm", "lower", "reprogram")
    before = FIRST if condition in ("lower", "reprogram") and operation == "store" else INITIAL
    after = SECOND if operation == "store" else INITIAL
    expectation = dict(model=model, operation=operation, condition=condition, slot=slot,
        mailbox=dram, target=dram + TARGET_OFFSET, site=iram + access,
        effectiveLevel=max(level, excm if condition == "excm" else 0),
        debugLevel=debug, expectedCause=(CAUSE_INSTRUCTION if is_instruction else
        CAUSE_DATA | slot << BREAK_SLOT_SHIFT) if eligible else 0,
        expectedHandlerBefore=before, expectedMemory=after, expectedSavedPs=ps,
        expectedRegister=SECOND if operation != "load" else INITIAL,
        gdbBreakpoint=iram + access if is_instruction else dram + TARGET_OFFSET,
        gdbKind=1 if is_instruction else 2)
    if condition == "lower":
        expectation["expectedSavedPs"] = PS_USER | (debug - 1)
    return bytes(image), expectation
