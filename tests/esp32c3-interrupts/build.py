#!/usr/bin/env python3
"""Build the original chip-register interrupt regression, without modifying firmware."""
from pathlib import Path
import argparse, subprocess
root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--riscv-cc',required=True)
p.add_argument('--output',type=Path,default=root/'.cache/irq-validation.elf')
a=p.parse_args();a.output.parent.mkdir(parents=True,exist_ok=True)
fixture=Path(__file__).resolve().parent
subprocess.run([a.riscv_cc,'-Os','-ffreestanding','-fno-builtin','-nostdlib',
 '-march=rv32imc_zicsr','-mabi=ilp32','-msmall-data-limit=0',
 '-DESP32C3_REGISTER_GUEST','-Wl,--build-id=none','-Wl,--strip-all',
 '-Wl,-T,'+str(fixture/'link.ld'),'-Wl,--defsym=controls_main=validation_main',
 '-I'+str(root/'include/hw/riscv/vendor/esp32c3'),
 str(fixture/'riscv-boot.S'),str(fixture/'validation.c'),'-lgcc','-o',str(a.output)],check=True)
print('Built interrupt regression ELF')
