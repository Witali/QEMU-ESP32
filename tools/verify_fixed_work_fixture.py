#!/usr/bin/env python3
"""Check the pinned IDF/toolchain's actual IRAM loop, not only its C source."""
import argparse
import hashlib
import json
from pathlib import Path
from elftools.elf.elffile import ELFFile

if not __debug__:
    raise RuntimeError('Run verification without Python -O')


def inspect(build):
    path = build/'fixed_work_probe.elf'
    with path.open('rb') as stream:
        elf = ELFFile(stream)
        symbol = elf.get_section_by_name('.symtab').get_symbol_by_name('fixed_work_kernel')[0]
        section = elf.get_section(symbol['st_shndx'])
        offset = symbol['st_value']-section['sh_addr']
        code = section.data()[offset:offset+symbol['st_size']]
        assert 'iram' in section.name.lower() and 0x40080000 <= symbol['st_value'] < 0x400a0000
        # mull a3,a3,a8 / add.n a3,a3,a9, three times; addi.n a2,-1;
        # bnez a2 back to the first mull. Reject changed compiler encodings
        # until reviewed, including unexpected alignment bytes in the loop.
        body = bytes.fromhex('8033829a338033829a338033829a330b2256b2fe')
        assert code.count(body) == 1, 'Unexpected kernel encoding; disassemble before measuring'
    config = json.loads((build/'project_description.json').read_text())
    forbidden = {'fatfs', 'sdmmc', 'esp_lcd', 'esp_driver_dac', 'esp_driver_sdmmc', 'esp_driver_sdspi'}
    assert not forbidden.intersection(config['build_components'])
    return {'elf_sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
            'section': section.name, 'address': hex(symbol['st_value']),
            'function_bytes': len(code), 'loop_hex': body.hex(),
            'kernel_code_sha256': hashlib.sha256(code).hexdigest(),
            'instructions_per_iteration': 8, 'machine_code_verified': True,
            'forbidden_components_absent': sorted(forbidden)}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--guest-build', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    result = inspect(args.guest_build.resolve())
    args.out.write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps(result, indent=2))
