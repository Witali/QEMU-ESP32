# SPDX-License-Identifier: GPL-2.0-or-later
"""Strict reader for the pinned ESP-IDF deprecated Wi-Fi compatibility aliases."""
import re


def require(condition, message):
    if not condition:
        raise ValueError(message)


def parse(text, *, header=None, rename=None, protected=()):
    values = {}
    positions = {}
    begin = end = None
    for index, line in enumerate(text.splitlines()):
        if line == '# Deprecated options for backward compatibility':
            require(begin is None, 'Unique deprecated-options section')
            begin = index
        elif line == '# End of deprecated options':
            require(end is None, 'Unique deprecated-options end')
            end = index
        match = re.fullmatch(r'(CONFIG_\w+)=(.*)', line)
        if match:
            key, value = match.groups()
            require(key not in values or values[key] == value,
                    'Conflicting effective SDK config values')
            values[key] = value
            positions.setdefault(key, []).append(index)

    repeated = {key: rows for key, rows in positions.items() if len(rows) > 1}
    if not repeated:
        return values
    require(header is not None and rename is not None,
            'Repeated SDK symbols require pinned rename and generated-header proof')
    require(begin is not None and end is not None and begin < end,
            'Bounded deprecated-options section')

    renames = {}
    for line in rename.splitlines():
        line = line.strip()
        if not line or line.startswith('#'):
            continue
        match = re.fullmatch(r'(CONFIG_\w+)\s+(CONFIG_\w+)', line)
        require(match is not None, 'Known pinned SDK rename grammar')
        old, new = match.groups()
        require(old not in renames, 'Unique SDK rename source')
        renames[old] = new

    definitions = {}
    for line in header.splitlines():
        if not re.match(r'^#define\s+CONFIG_', line):
            continue
        match = re.fullmatch(r'#define\s+(CONFIG_\w+)\s+(.+)', line)
        require(match is not None, 'Known generated CONFIG definition')
        key, value = match.groups()
        require(key not in definitions, 'Unique generated CONFIG definition')
        definitions[key] = value.strip()

    for key, rows in repeated.items():
        require(key not in protected and len(rows) == 2 and
                all(begin < row < end for row in rows),
                'Only two noncritical deprecated alias assignments')
        require(key.startswith(('CONFIG_ESP32_WIFI_', 'CONFIG_WPA_MBEDTLS_')) and key in renames,
                'Only SDK-declared legacy Wi-Fi aliases may repeat')
        canonical = renames[key]
        require(canonical.startswith('CONFIG_ESP_WIFI_') and
                canonical in values and len(positions[canonical]) == 1 and
                values[canonical] == values[key],
                'Unique canonical SDK value agrees with deprecated alias')
        require(definitions.get(key) == canonical,
                'Generated legacy macro names its exact SDK canonical symbol')
        expected = '1' if values[canonical] == 'y' else values[canonical]
        require(definitions.get(canonical) == expected,
                'Generated canonical macro agrees with effective SDK value')
    return values
