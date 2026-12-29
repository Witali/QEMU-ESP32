#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure fixture/layout/protocol controls; no QEMU, compiler or device."""

import ast
from pathlib import Path
import struct
import sys
import unittest
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parents[2] / "tools"
sys.path.insert(0, str(TOOLS))
from test_xtensa_watchpoints import Rsp, cases, check_words
from xtensa_watchpoint_fixture import (
    CORES, DONE, ENTRY, INITIAL, SECOND, fixture,
)


class FakeSocket:
    def __init__(self, incoming=b""):
        self.incoming = bytearray(incoming)
        self.writes = []
        self.reads = 0

    def settimeout(self, value):
        if value <= 0:
            raise ValueError("Invalid socket deadline")

    def recv(self, size):
        self.reads += 1
        raw = bytes(self.incoming[:size])
        del self.incoming[:size]
        return raw

    def sendall(self, data):
        self.writes.append(data)


class FixtureContract(unittest.TestCase):
    def test_all_case_layouts_and_independent_result_guards(self):
        rows = list(cases(False))
        self.assertEqual(len(rows), 58)
        for model, operation, condition, slot in rows:
            with self.subTest(model=model, operation=operation, condition=condition, slot=slot):
                image, expected = fixture(model, operation, condition, slot)
                self.assertEqual(image[:7], b"\x7fELF\x01\x01\x01")
                self.assertEqual(struct.unpack_from("<H", image, 18)[0], 94)
                self.assertEqual(struct.unpack_from("<I", image, 24)[0], CORES[model][0] + ENTRY)
                self.assertEqual(struct.unpack_from("<H", image, 44)[0], 2)
                program = struct.unpack_from("<IIIIIIII", image, 52)
                data = struct.unpack_from("<IIIIIIII", image, 84)
                self.assertEqual(program[2], CORES[model][0])
                self.assertEqual(data[2], expected["mailbox"])
                self.assertEqual(data[4], data[5])
                self.assertLessEqual(data[1] + data[4], len(image))
                self.assertEqual(struct.unpack_from("<I", image, data[1] + 0x100)[0], INITIAL)
                self.assertLess(program[2] + 0x3ff, expected["site"])
                self.assertLess(expected["site"], program[2] + program[4])
                words = [0] * 10
                words[0], words[1] = DONE, expected["expectedCause"]
                words[5], words[8] = expected["expectedRegister"], expected["expectedMemory"]
                words[9] = expected["expectedCause"]
                if expected["expectedCause"]:
                    words[2:5] = [expected["site"], expected["expectedSavedPs"],
                                  expected["expectedHandlerBefore"]]
                check_words(words, expected)
                for index in (0, 1, 5, 8, 9):
                    bad = list(words)
                    bad[index] ^= 1
                    with self.assertRaises(RuntimeError):
                        check_words(bad, expected)

    def test_baseline_is_three_masked_store_discriminators(self):
        self.assertEqual(list(cases(True)), [(model, "store", "equal", 0) for model in CORES])

    def test_sticky_debug_cause_after_reset_is_observed_without_weakening_handler(self):
        _, expected = fixture("esp8266", "store", "lower")
        words = [DONE, 4, expected["site"], expected["expectedSavedPs"],
                 expected["expectedHandlerBefore"], SECOND,
                 expected["expectedHandlerBefore"], 4, SECOND, 4]
        check_words(words, expected, initial_debug_cause=4)
        for index in (1, 2, 3, 4, 7, 9):
            bad = list(words)
            bad[index] ^= 1
            with self.subTest(index=index), self.assertRaises(RuntimeError):
                check_words(bad, expected, initial_debug_cause=4)

    def test_invalid_fixture_inputs_rejected(self):
        for arguments in (("esp8266", "bad", "equal"),
                          ("esp8266", "store", "unknown"),
                          ("esp8266", "store", "below", 1),
                          ("esp32", "instruction", "above")):
            with self.subTest(arguments=arguments), self.assertRaises(ValueError):
                fixture(*arguments)

    def test_required_python_paths_have_no_assert_statements(self):
        for name in ("test_xtensa_watchpoints.py", "xtensa_watchpoint_fixture.py"):
            tree = ast.parse((TOOLS / name).read_bytes())
            self.assertFalse(any(isinstance(node, ast.Assert) for node in ast.walk(tree)))


class RspContract(unittest.TestCase):
    def test_required_io_and_reply_checksum(self):
        connection = FakeSocket(b"+$OK#9a")
        rsp = Rsp(connection, 2, 0x3ffe8100)
        reply = rsp.exchange(rsp.insert)
        self.assertEqual(reply, "OK")
        self.assertGreater(connection.reads, 0)
        self.assertEqual(len(connection.writes), 2)
        self.assertEqual(connection.writes[-1], b"+")

    def test_undeclared_commands_do_not_write(self):
        connection = FakeSocket()
        with self.assertRaises(RuntimeError):
            Rsp(connection, 2, 0x3ffe8100).exchange("Z2,0,4")
        self.assertEqual(connection.writes, [])

    def test_resume_consumes_ack_without_waiting_for_a_stop(self):
        connection = FakeSocket(b"+")
        rsp = Rsp(connection, 2, 0x3ffe8100)
        rsp.resume()
        self.assertEqual(connection.reads, 1)
        self.assertEqual(connection.writes, [b"$c#63"])
        with self.assertRaises(RuntimeError):
            rsp.exchange("c")
        self.assertEqual(connection.reads, 1)

    def test_bad_ack_checksum_eof_and_escape_are_rejected(self):
        for wire in (b"-", b"+$OK#00", b"+$OK#", b"+$}#7d"):
            with self.subTest(wire=wire):
                connection = FakeSocket(wire)
                with self.assertRaises(RuntimeError):
                    Rsp(connection, 2, 0x3ffe8100).exchange("?")
                self.assertEqual(len(connection.writes[:1]), 1)

    def test_expired_deadline_never_reads(self):
        connection = FakeSocket()
        with patch("test_xtensa_watchpoints.time.monotonic", return_value=2):
            with self.assertRaises(RuntimeError):
                Rsp(connection, 1, 0x40100400).byte(1)
        self.assertEqual(connection.reads, 0)


if __name__ == "__main__":
    unittest.main()
