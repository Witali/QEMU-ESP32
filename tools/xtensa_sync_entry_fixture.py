# SPDX-License-Identifier: GPL-2.0-or-later
"""Vendor-free call0 entry/return fixture for a future optional QEMU hook.

This constructs a separate synthetic test ELF, not a modified application or
SDK image. Construction never starts a guest or establishes HLE acceptance.
The ordinary callee records A0/A1/A2..A7 and returns a distinct fallback value.
"""

import argparse
import hashlib
import json
from pathlib import Path
import struct

from xtensa_watchpoint_fixture import Code, CORES, ENTRY, PS_USER, SR_PS
from xtensa_watchpoint_fixture import SR_DBREAKC, SR_IBREAKENABLE, SR_INTENABLE

CALLEE_OFFSET = 0x600
CODE_GUARD_OFFSET, CODE_GUARD_BYTES = 0x300, 0x400
STACK_OFFSET, STACK_CANARY_OFFSET = 0x400, 0x3e0
STACK_CANARY = bytes(range(0x40, 0x80))
MAILBOX_WORDS = 16
DONE = 0xe17e0001
FALLBACK_RESULT = 0x55667788
ARGUMENTS = (0x11223344, 0x55667788, 0x99aabbcc,
             0xddeeff00, 0x01020304, 0x50607080)
CALLEE_SAVED_MARKER = 0x4321fedc
OPCODE_CALL0 = 0x5
OPCODE_NOP_N, OPCODE_RET_N = 0xf03d, 0xf00d
CALL_OFFSET_BITS, CALL_OFFSET_SHIFT = 18, 6


def need(condition, message):
    if not condition:
        raise ValueError(message)


def call0_word(pc, target):
    """Encode the retained Xtensa signed word-relative CALL0 operand."""
    need(type(pc) is int and type(target) is int and
         0 <= pc < 2**32 - 4 and 0 <= target < 2**32, 'CALL0 address type/range')
    delta = target - ((pc & ~3) + 4)
    need(delta % 4 == 0 and -(1 << (CALL_OFFSET_BITS - 1)) <= delta // 4 <
         (1 << (CALL_OFFSET_BITS - 1)), 'CALL0 displacement/alignment')
    return OPCODE_CALL0 | ((delta // 4) & ((1 << CALL_OFFSET_BITS) - 1)) << CALL_OFFSET_SHIFT


def decode_call0(pc, word):
    need(type(word) is int and 0 <= word < 2**24 and word & 63 == OPCODE_CALL0,
         'Exact CALL0 encoding')
    relative = word >> CALL_OFFSET_SHIFT
    if relative & (1 << (CALL_OFFSET_BITS - 1)):
        relative -= 1 << CALL_OFFSET_BITS
    return (pc & ~3) + 4 + relative * 4


def emit_dense(code, word):
    need(word in (OPCODE_NOP_N, OPCODE_RET_N) and code.pc + 2 <= len(code.data),
         'Declared dense opcode/bounds')
    code.data[code.pc:code.pc + 2] = word.to_bytes(2, 'little')
    code.pc += 2


def fixture(model):
    need(model in CORES, 'Unsupported fixture model')
    iram, dram, _, _, _, slots = CORES[model]
    code = Code()
    code.literal(12, dram)
    code.literal(1, dram + STACK_OFFSET)
    code.literal(15, CALLEE_SAVED_MARKER)
    code.literal(2, 0)
    code.wsr(SR_INTENABLE, 2)
    code.wsr(SR_IBREAKENABLE, 2)
    for slot in range(slots):
        code.wsr(SR_DBREAKC + slot, 2)
    code.literal(2, PS_USER)
    code.wsr(SR_PS, 2)
    code.emit(0x002000)  # ISYNC, after the explicit call0/non-windowed PS.
    for reg, argument in enumerate(ARGUMENTS, 2):
        code.literal(reg, argument)
    call_site = code.pc
    code.emit(call0_word(iram + call_site, iram + CALLEE_OFFSET))
    return_pc = iram + code.pc
    code.store(0, 12, 2)
    code.store(1, 12, 3)
    code.store(2, 12, 4)
    code.rsr(2, SR_PS)
    code.store(2, 12, 5)
    code.store(15, 12, 14)
    code.literal(2, DONE)
    code.store(2, 12)
    code.jump(code.pc)
    caller_end = code.pc
    need(caller_end < CALLEE_OFFSET, 'Caller overlaps callee')

    code.pc = CALLEE_OFFSET
    emit_dense(code, OPCODE_NOP_N)
    code.store(0, 12, 6)
    code.store(1, 12, 7)
    for reg in range(2, 8):
        code.store(reg, 12, 8 + reg - 2)
    code.literal(2, FALLBACK_RESULT)
    emit_dense(code, OPCODE_RET_N)
    callee_end = code.pc
    need(callee_end <= CODE_GUARD_OFFSET + CODE_GUARD_BYTES,
         'Callee/literals exceed owned guard window')

    data = bytearray(0x500)
    data[STACK_CANARY_OFFSET:STACK_CANARY_OFFSET + len(STACK_CANARY)] = STACK_CANARY
    code_offset = 0x100
    data_offset = code_offset + len(code.data)
    image = bytearray(data_offset + len(data))
    ident = b'\x7fELF\x01\x01\x01' + bytes(9)
    struct.pack_into('<16sHHIIIIIHHHHHH', image, 0, ident, 2, 94, 1,
                     iram + ENTRY, 52, 0, 0, 52, 32, 2, 0, 0, 0)
    struct.pack_into('<8I', image, 52, 1, code_offset, iram, iram,
                     len(code.data), len(code.data), 5, 4)
    struct.pack_into('<8I', image, 84, 1, data_offset, dram, dram,
                     len(data), len(data), 6, 4)
    image[code_offset:data_offset] = code.data
    image[data_offset:] = data
    guard = bytes(code.data[CODE_GUARD_OFFSET:CODE_GUARD_OFFSET + CODE_GUARD_BYTES])
    expected = dict(model=model, entry=iram + ENTRY, hookEntry=iram + CALLEE_OFFSET,
        callSite=iram + call_site, returnPc=return_pc, mailbox=dram,
        stack=dram + STACK_OFFSET, stackCanary=dram + STACK_CANARY_OFFSET,
        arguments=list(ARGUMENTS), fallbackResult=FALLBACK_RESULT,
        futureHookResult=sum(ARGUMENTS) & 0xffffffff, ps=PS_USER,
        codeGuardAddress=iram + CODE_GUARD_OFFSET, codeGuardBytes=CODE_GUARD_BYTES,
        codeGuardSHA256=hashlib.sha256(guard).hexdigest(),
        callerEnd=iram + caller_end, calleeEnd=iram + callee_end,
        firmwareModified=False, executed=False, hookQualified=False,
        abiQualified=False, networkingQualified=False)
    return bytes(image), expected


def check_mailbox(words, expected, canary, *, intercepted=False):
    """Assess a stopped snapshot; this does not collect a guest or prove closure."""
    need(type(intercepted) is bool, 'Explicit interception expectation')
    need(type(words) is list and len(words) == MAILBOX_WORDS and
         all(type(value) is int and 0 <= value <= 0xffffffff for value in words),
         'Typed complete mailbox')
    need(type(canary) is bytes and canary == STACK_CANARY, 'Stack canary changed/incomplete')
    need(words[0] == DONE and words[2] == expected['returnPc'] and
         words[3] == expected['stack'] and words[5] == expected['ps'] and
         words[14] == CALLEE_SAVED_MARKER, 'Call0 return/stack/PS/callee-saved mismatch')
    need(words[1] == 0 and words[15] == 0, 'Reserved mailbox word changed')
    result = expected['futureHookResult'] if intercepted else expected['fallbackResult']
    need(words[4] == result, 'Call0 result mismatch')
    if intercepted:
        need(words[6:14] == [0] * 8, 'Ordinary callee body ran after interception')
    else:
        need(words[6:14] == [expected['returnPc'], expected['stack']] + expected['arguments'],
             'Callee did not observe the exact A0/A1/A2..A7 values')
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--model', choices=tuple(CORES), required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    image, expected = fixture(args.model)
    args.out.mkdir(parents=False, exist_ok=False)
    (args.out / 'fixture.elf').write_bytes(image)
    (args.out / 'expected.json').write_text(json.dumps(expected, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(dict(prepared=True, model=args.model, guestStarted=False,
                         firmwareModified=False, hookQualified=False)))


if __name__ == '__main__':
    main()
