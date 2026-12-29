#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Pure controls for real-reader success and adversarial alias metadata."""
from pathlib import Path
import importlib.util
import unittest

spec = importlib.util.spec_from_file_location('alias_reader', Path(__file__).resolve().parents[2] / 'tools/sdkconfig_aliases.py')
reader = importlib.util.module_from_spec(spec)
spec.loader.exec_module(reader)

KEY = 'CONFIG_ESP32_WIFI_STATIC_RX_BUFFER_NUM'
CANONICAL = 'CONFIG_ESP_WIFI_STATIC_RX_BUFFER_NUM'
CFG = (CANONICAL + '=10\n# Deprecated options for backward compatibility\n' +
       KEY + '=10\n' + KEY + '=10\n# End of deprecated options\n')
HEADER = '#define ' + CANONICAL + ' 10\n#define ' + KEY + ' ' + CANONICAL + '\n'
RENAME = KEY + ' ' + CANONICAL + '\n'


class AliasReader(unittest.TestCase):
    def reject(self, cfg=CFG, header=HEADER, rename=RENAME, **kwargs):
        with self.assertRaises(ValueError):
            reader.parse(cfg, header=header, rename=rename, **kwargs)

    def test_unique_original_contract(self):
        self.assertEqual(reader.parse('CONFIG_BT_ENABLED=y\n'), {'CONFIG_BT_ENABLED': 'y'})

    def test_valid_lf_and_crlf(self):
        for newline in ('\n', '\r\n'):
            result = reader.parse(CFG.replace('\n', newline), header=HEADER.replace('\n', newline),
                                  rename=RENAME.replace('\n', newline))
            self.assertEqual(result[KEY], result[CANONICAL])

    def test_sdk_declared_wpa_alias(self):
        old, new = 'CONFIG_WPA_MBEDTLS_CRYPTO', 'CONFIG_ESP_WIFI_MBEDTLS_CRYPTO'
        result = reader.parse(CFG.replace(KEY, old).replace(CANONICAL, new),
                              header=HEADER.replace(KEY, old).replace(CANONICAL, new),
                              rename=RENAME.replace(KEY, old).replace(CANONICAL, new))
        self.assertEqual(result[old], result[new])

    def test_conflicting_repeat(self):
        self.reject(cfg=CFG.replace(KEY + '=10\n# End', KEY + '=11\n# End'))

    def test_primary_duplicate(self):
        self.reject(cfg=KEY + '=10\n' + CFG.replace(KEY + '=10\n', '', 1))

    def test_critical_duplicate(self):
        self.reject(protected={KEY})
        self.reject(cfg=CFG.replace(KEY, 'CONFIG_BT_ENABLED'),
                    header=HEADER.replace(KEY, 'CONFIG_BT_ENABLED'),
                    rename=RENAME.replace(KEY, 'CONFIG_BT_ENABLED'))

    def test_unknown_alias(self):
        self.reject(rename='')

    def test_header_missing_or_wrong_alias(self):
        self.reject(header=HEADER.splitlines()[0] + '\n')
        self.reject(header=HEADER.replace(' ' + CANONICAL + '\n', ' CONFIG_ESP_WIFI_OTHER\n'))

    def test_wrong_canonical_config_or_header(self):
        self.reject(cfg=CFG.replace(CANONICAL + '=10', CANONICAL + '=11'))
        self.reject(header=HEADER.replace(CANONICAL + ' 10', CANONICAL + ' 11'))

    def test_duplicate_header(self):
        self.reject(header=HEADER + HEADER.splitlines()[0] + '\n')

    def test_cyclic_header(self):
        self.reject(header=HEADER.replace(CANONICAL + ' 10', CANONICAL + ' ' + KEY))

    def test_ambiguous_or_malformed_rename(self):
        self.reject(rename=RENAME + RENAME)
        self.reject(rename=RENAME + 'invalid mapping\n')

    def test_third_repeat(self):
        self.reject(cfg=CFG.replace('# End', KEY + '=10\n# End'))

    def test_missing_or_repeated_section(self):
        self.reject(cfg=CFG.replace('# Deprecated options for backward compatibility\n', ''))
        self.reject(cfg=CFG + '# Deprecated options for backward compatibility\n')

    def test_missing_provenance(self):
        with self.assertRaises(ValueError):
            reader.parse(CFG)


if __name__ == '__main__':
    unittest.main()
