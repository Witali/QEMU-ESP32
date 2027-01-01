#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Synthetic code-identity/layout controls; no device, guest or network."""

import copy
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import esp8266_wifi_hle_profile as hle

CODE_ADDRESS = 0x40210000
DATA_ADDRESS = 0x3ffe9000
DATA_CANARY = b'LOCAL-DATA-CANARY'


def fixture():
    strings = bytearray(b'\0')
    symbols = bytearray(16)
    code = bytearray()
    for i, name in enumerate(hle.REQUIRED):
        at = len(strings)
        strings.extend(name.encode() + b'\0')
        symbols.extend(struct.pack('<IIIBBH', at, CODE_ADDRESS + len(code), 8, 0x12, 0, 1))
        code.extend(bytes([i + 1]) * 8)
    at = len(strings)
    strings.extend(b'WIFI_EVENT\0')
    symbols.extend(struct.pack('<IIIBBH', at, DATA_ADDRESS, 4, 0x11, 0, 4))
    image = bytearray(0x100)
    code_offset = len(image)
    image.extend(code)
    data_offset = len(image)
    image.extend(DATA_CANARY)
    string_offset = len(image)
    image.extend(strings)
    image.extend(bytes((-len(image)) & 3))
    symbol_offset = len(image)
    image.extend(symbols)
    section_offset = len(image)
    sections = [(0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
                (0, 1, 6, CODE_ADDRESS, code_offset, len(code), 0, 0, 4, 0),
                (0, 3, 0, 0, string_offset, len(strings), 0, 0, 1, 0),
                (0, 2, 0, 0, symbol_offset, len(symbols), 2, 1, 4, 16),
                (0, 1, 3, DATA_ADDRESS, data_offset, len(DATA_CANARY), 0, 0, 4, 0)]
    for row in sections:
        image.extend(struct.pack('<10I', *row))
    ident = b'\x7fELF\x01\x01\x01' + bytes(9)
    struct.pack_into('<16sHHIIIIIHHHHHH', image, 0, ident, 2, 94, 1, CODE_ADDRESS,
                     52, section_offset, 0, 52, 32, 2, 40, 5, 0)
    struct.pack_into('<8I', image, 52, 1, code_offset, CODE_ADDRESS, CODE_ADDRESS,
                     len(code), len(code), 5, 4)
    struct.pack_into('<8I', image, 84, 1, data_offset, DATA_ADDRESS, DATA_ADDRESS,
                     len(DATA_CANARY), len(DATA_CANARY), 6, 4)
    return bytes(image)


class ProfileTests(unittest.TestCase):
    def setUp(self):
        self.image = fixture()
        self.profile = hle.inspect_elf(self.image)

    def test_exact_code_inventory_is_not_runtime_or_abi_acceptance(self):
        self.assertEqual([r['symbol'] for r in self.profile['functions']], list(hle.REQUIRED))
        self.assertEqual(self.profile['missingOptional'], list(hle.OPTIONAL))
        for name in ('firmwarePatched', 'runtimeHookImplemented', 'abiQualified',
                     'guestCallbackOwnershipQualified', 'networkQualified'):
            self.assertFalse(self.profile[name])

    def test_configuration_data_and_full_image_fingerprint_are_not_exported(self):
        encoded = json.dumps(self.profile).encode()
        self.assertNotIn(DATA_CANARY, encoded)
        self.assertNotIn(hle.digest(self.image).encode(), encoded)
        self.assertEqual(self.profile['dataSymbolLayout'],
                         [dict(symbol='WIFI_EVENT', address=DATA_ADDRESS, bytes=4)])

    def test_exact_current_code_guard_and_negative_reads(self):
        original = copy.deepcopy(self.profile)
        read = Mock(return_value=bytes([1]) * 8)
        self.assertTrue(hle.verify_function(self.profile, hle.REQUIRED[0], read))
        read.assert_called_once_with(CODE_ADDRESS, 8)
        for data in (b'', bytes([2]) * 8, bytearray([1] * 8)):
            with self.subTest(data_type=type(data)), self.assertRaises(ValueError):
                hle.verify_function(self.profile, hle.REQUIRED[0], lambda a, n: data)
        self.assertEqual(self.profile, original)

    def test_unknown_symbol_never_reads_guest_memory(self):
        read = Mock()
        with self.assertRaises(ValueError):
            hle.verify_function(self.profile, 'not-selected', read)
        read.assert_not_called()

    def test_bad_header_ranges_and_missing_boundary(self):
        cases = [b'', self.image[:51], b'bad!' + self.image[4:]]
        for offset, value in ((18, 3), (42, 0), (44, 65535), (48, 65535)):
            b = bytearray(self.image)
            struct.pack_into('<H', b, offset, value)
            cases.append(bytes(b))
        cases.append(self.image.replace(b'esp_wifi_init\0', b'not_wifi_init\0'))
        b = bytearray(self.image)
        struct.pack_into('<I', b, 52 + 24, 4)  # Selected code load lost PF_X.
        cases.append(bytes(b))
        b = bytearray(self.image)
        struct.pack_into('<I', b, 84 + 8, CODE_ADDRESS)  # Overlapping load.
        cases.append(bytes(b))
        for data in cases:
            with self.subTest(size=len(data)), self.assertRaises(ValueError):
                hle.inspect_elf(data)

    def test_profile_rejects_wrong_target_duplicates_and_bogus_qualification(self):
        for key, value in (('schemaVersion', True), ('target', 'esp32'),
                           ('abiQualified', True), ('runtimeHookImplemented', True),
                           ('networkQualified', True), ('missingOptional', [])):
            data = copy.deepcopy(self.profile)
            data[key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                hle.validate_profile(data)
        data = copy.deepcopy(self.profile)
        data['functions'][1] = copy.deepcopy(data['functions'][0])
        with self.assertRaises(ValueError):
            hle.validate_profile(data)

    def test_profile_rejects_unbounded_code_and_data_layout(self):
        for key, value in (('address', True), ('address', 0x60000000),
                           ('bytes', 0), ('bytes', hle.MAX_FUNCTION_BYTES + 1),
                           ('codeSHA256', 'g' * 64)):
            data = copy.deepcopy(self.profile)
            data['functions'][0][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                hle.validate_profile(data)
        data = copy.deepcopy(self.profile)
        data['dataSymbolLayout'][0]['address'] = 0x60000000
        with self.assertRaises(ValueError):
            hle.validate_profile(data)

    def test_isolated_cli_preserves_input_and_refuses_overwrite(self):
        with tempfile.TemporaryDirectory(prefix='esp8266-hle-profile-') as temp:
            root = Path(temp)
            elf, output = root / 'fixture.elf', root / 'profile.json'
            elf.write_bytes(self.image)
            argv = [sys.executable, '-I', '-B', '-S', str(ROOT / 'tools/esp8266_wifi_hle_profile.py'),
                    '--elf', str(elf), '--out', str(output)]
            result = subprocess.run(argv, capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 0)
            self.assertEqual(json.loads(output.read_bytes()), self.profile)
            self.assertEqual(elf.read_bytes(), self.image)
            previous = output.read_bytes()
            result = subprocess.run(argv, capture_output=True, timeout=10)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(output.read_bytes(), previous)


if __name__ == '__main__':
    unittest.main()
