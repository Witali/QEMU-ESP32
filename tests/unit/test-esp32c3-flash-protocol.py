#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Exercise required SPI test I/O and failures without QEMU or sockets."""

import ast
from pathlib import Path
import types
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "esp32c3_flash_test.py"


def load(optimize):
    module = types.ModuleType("flash_protocol_fixture")
    exec(compile(SOURCE.read_bytes(), str(SOURCE), "exec", optimize=optimize),
         module.__dict__)
    return module


class Stream:
    def __init__(self, replies):
        self.replies = iter(replies)
        self.writes = []
        self.reads = 0

    def write(self, data):
        self.writes.append(data)
        return len(data)

    def readline(self):
        self.reads += 1
        return next(self.replies, b"")


def scripted_machine(module, modes, corrupt=None):
    """Provide fixed replies, recording every actual transfer and write."""
    machine = module.Machine.__new__(module.Machine)
    machine.size = 2 * 1024 * 1024
    machine.pattern = bytes(range(64))
    machine.contents = {addr: bytes([index + 1]) * 64 for index, addr in
                        enumerate((0, 0x12340, machine.size - 64))}
    script = []

    def add(opcode, reply=b"", checked=False, **kwargs):
        script.append((opcode, kwargs, reply, checked))

    add(0x9f, b"\xef\x40\x15", True, rx=3)
    add(0x9f, b"\xef\x40\x15", True, tx=b"\xff", rx=3)
    if modes:
        add(0x35, b"\x00", True, rx=1)
        add(0xeb, b"\xff" * 64, True, rx=64, addr=0, mode="qio")
        add(0x6b, b"\xff" * 64, True, rx=64, addr=0, mode="qout")
        add(0x31, tx=b"\x02")
        add(0x35, b"\x00", True, rx=1)
        add(0x06)
        add(0x05, b"\x02", True, rx=1)
        add(0x31, tx=b"\x02")
        add(0x35, b"\x02", True, rx=1)
        add(0x05, b"\x00", True, rx=1)
    for addr in machine.contents:
        for mode in module.MODES if modes else ("slow",):
            for special in (False, True):
                add(module.MODES[mode][0], machine.contents[addr], True,
                    rx=64, addr=addr, mode=mode, special=special)
    add(0x03, machine.contents[machine.size - 64][-16:] +
        machine.contents[0][:48], True, rx=64, addr=machine.size - 16)
    addr = machine.size - 8192
    add(0x06)
    add(0x02, tx=machine.pattern, addr=addr)
    add(0x03, machine.pattern, True, rx=64, addr=addr)
    add(0x06)
    add(0x20, addr=addr)
    add(0x03, b"\xff" * 64, True, rx=64, addr=addr)
    add(0x03, machine.contents[machine.size - 64], True,
        rx=64, addr=machine.size - 64)
    add(0x03, machine.contents[0], True, rx=64, addr=0)
    if modes:
        add(0x35, b"\x00", True, rx=1)
        add(0x35, b"\x02", True, rx=1)
        add(0x05, b"\x00", True, rx=1)
    machine.calls, machine.writes = [], []

    def transfer(opcode, **kwargs):
        index = len(machine.calls)
        machine.calls.append((opcode, kwargs))
        expected, arguments, reply, _ = script[index]
        if (opcode, kwargs) != (expected, arguments):
            raise RuntimeError("Unexpected SPI operation")
        if index == corrupt:
            reply = bytes([reply[0] ^ 2]) + reply[1:]
        return reply

    machine.transfer = transfer
    machine.write = lambda reg, value: machine.writes.append((reg, value))
    return machine, script


class RequiredBehavior(unittest.TestCase):
    def test_no_required_assertions_remain(self):
        self.assertFalse(any(isinstance(node, ast.Assert)
                             for node in ast.walk(ast.parse(SOURCE.read_bytes()))))

    def test_protocol_io_and_irq_skip_at_all_optimization_levels(self):
        for optimize in (0, 1, 2):
            with self.subTest(optimize=optimize):
                module = load(optimize)
                machine = module.Machine.__new__(module.Machine)
                machine.stream = Stream([b"IRQ raise 1\n", b"OK 0x12\n"])
                result = machine.command("readl 0x60002000")
                self.assertEqual(result, ["0x12"])
                self.assertEqual(machine.stream.writes, [b"readl 0x60002000\n"])
                self.assertEqual(machine.stream.reads, 2)

    def test_bad_reply_and_eof_always_fail_after_actual_io(self):
        for optimize in (0, 1, 2):
            for reply in (b"FAIL invalid\n", b""):
                with self.subTest(optimize=optimize, reply=reply):
                    module = load(optimize)
                    machine = module.Machine.__new__(module.Machine)
                    machine.stream = Stream([reply])
                    with self.assertRaises(RuntimeError):
                        machine.command("readl 0x60002000")
                    self.assertEqual(len(machine.stream.writes), 1)
                    self.assertEqual(machine.stream.reads, 1)

    def test_complete_flash_operation_sequences_survive_optimization(self):
        for optimize in (0, 1, 2):
            for modes, count in ((False, 13), (True, 53)):
                with self.subTest(optimize=optimize, modes=modes):
                    module = load(optimize)
                    machine, script = scripted_machine(module, modes)
                    result = machine.run("ef4015", modes)
                    self.assertEqual(result, count)
                    self.assertEqual(len(machine.calls), len(script))
                    expected_writes = []
                    if modes:
                        for value in (0, 0x200):
                            expected_writes.extend([
                                (module.CMD, module.WREN),
                                (module.CTRL, 1 << 22),
                                (module.STATUS, value),
                                (module.CMD, module.WRSR)])
                    self.assertEqual(machine.writes, expected_writes)

    def test_each_bad_flash_result_stops_at_the_failed_transfer(self):
        for optimize in (0, 1, 2):
            for modes in (False, True):
                module = load(optimize)
                _, script = scripted_machine(module, modes)
                for index, (_, _, _, checked) in enumerate(script):
                    if not checked:
                        continue
                    with self.subTest(optimize=optimize, modes=modes, index=index):
                        machine, _ = scripted_machine(module, modes, index)
                        with self.assertRaises(RuntimeError):
                            machine.run("ef4015", modes)
                        self.assertEqual(len(machine.calls), index + 1)


if __name__ == "__main__":
    unittest.main()
