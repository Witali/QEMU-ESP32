"""Prepare this build's exact f440 overlay and shared transport header only."""
import argparse
import hashlib
import json
from pathlib import Path
from contract import load, ROOT

ORIGINAL = 'fc0d43dc419c3b1e57ddc431569a732d13f0012b4ea4030701b9f13a392d31e8'
GENERATED = 'f440987daedea86d0bd59fc5faa0ab6a056fddec13f5f8f9dfc728dabe0c431a'
SDK_FILES = {
    'components/esp_hw_support/spi_bus_lock.c': ORIGINAL,
    'components/esp_driver_spi/src/gpspi/spi_master.c': 'a1c65d5f9ac3338a146ff5c3cb191b2eab0986bc885acefe36a29e3dd62f9c59',
    'components/esp_lcd/spi/esp_lcd_panel_io_spi.c': '230e05edb44c095fa1a10dbf8fc67444ac390a48ae3c1950efcb40a8438606db',
}


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def overlay(raw):
    if sha(raw) != ORIGINAL:
        raise ValueError('Only the pinned IDF6.1.1 source is accepted')
    text = raw.decode()
    start = text.index('SPI_BUS_LOCK_ISR_ATTR static inline bool bg_exit_core(')
    end = text.index('\nIRAM_ATTR static inline void dev_wait_prepare', start)
    body = text[start:end]
    old = '    if (lock->acquiring_dev) {\n        if (status & DEV_BG_MASK(lock->acquiring_dev)) {'
    assert body.count(old) == 1
    body = body.replace(old, '    spi_bus_lock_dev_t *acquiring_dev = (spi_bus_lock_dev_t *)lock->acquiring_dev;\n'
                        '    if (acquiring_dev) {\n        if (status & DEV_BG_MASK(acquiring_dev)) {', 1)
    old = '            resume_dev_in_isr(lock->acquiring_dev, do_yield);'
    assert body.count(old) == 2
    body = body.replace(old, '            resume_dev_in_isr(acquiring_dev, do_yield);', 1)
    body = body.replace(old, '            resume_dev_in_isr(desired_dev, do_yield);', 1)
    old = '            BUS_LOCK_DEBUG_EXECUTE_CHECK(bg_yield);\n            BUS_LOCK_DEBUG_EXECUTE_CHECK(desired_dev);'
    assert body.count(old) == 1
    body = body.replace(old, '            assert(desired_dev);\n            BUS_LOCK_DEBUG_EXECUTE_CHECK(bg_yield);', 1)
    result = (text[:start] + body + text[end:]).encode()
    if sha(result) != GENERATED:
        raise ValueError('Generated overlay differs from the frozen f440 source')
    return result


def prepare(idf, output):
    c = load();idf = Path(idf).resolve();output = Path(output).resolve()
    if output.is_relative_to(idf):
        raise ValueError('Output must not be inside the shared SDK')
    inputs = {name: (idf / name).read_bytes() for name in SDK_FILES}
    if any(sha(data) != SDK_FILES[name] for name, data in inputs.items()):
        raise ValueError('Pinned SDK source mismatch')
    patched = overlay(inputs['components/esp_hw_support/spi_bus_lock.c'])
    header = '#pragma once\n'
    for name in ('draw_count', 'width', 'stripe_rows', 'clock_hz', 'queue_depth',
                 'sck', 'mosi', 'cs', 'dc', 'reset', 'backlight'):
        header += f'#define PROBE_{name.upper()} {c[name]}\n'
    header += 'static const unsigned probe_owner_cores[3] = {0,1,1};\n'
    header += 'static const unsigned probe_isr_cores[3] = {0,0,1};\n'
    output.mkdir(parents=True, exist_ok=True)
    (output / 'spi_bus_lock.c').write_bytes(patched)
    (output / 'probe_config.h').write_text(header)
    receipt = {'sdk_source_sha256': SDK_FILES, 'overlay_sha256': sha(patched),
               'upstream_commit': 'a16c00376b85ffcf48b1ba53e96d83dd47f76fd5',
               'shared_sdk_edited': False, 'draw_count': c['draw_count'], 'cases': c['cases'],
               'source_sha256': {name: sha((ROOT/name).read_bytes()) for name in (
                   'transport.json', 'contract.py', 'prepare.py', 'firmware/CMakeLists.txt',
                   'firmware/main/CMakeLists.txt', 'firmware/main/probe.c', 'firmware/sdkconfig.defaults')}}
    (output / 'source-receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    return receipt


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--idf-root', required=True, type=Path)
    p.add_argument('--output', required=True, type=Path)
    a = p.parse_args();print(json.dumps(prepare(a.idf_root, a.output)))
