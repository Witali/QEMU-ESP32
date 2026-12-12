"""Package an already built, isolated SDK fixture. Does not build or flash."""
import argparse
import hashlib
import json
from pathlib import Path
from prepare import GENERATED
from contract import ROOT


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def package(build, output):
    build = Path(build).resolve();output = Path(output).resolve()
    if not output.is_relative_to(ROOT.parents[1] / '.build') or not build.is_relative_to(ROOT.parents[1] / '.build'):
        raise ValueError('Package must stay in this task .build')
    if output.exists():
        raise ValueError('Fresh package required')
    overlay = build / 'probe-generated/spi_bus_lock.c'
    if sha(overlay) != GENERATED:
        raise ValueError('Wrong generated SPI overlay')
    source_receipt=json.loads((build/'probe-generated/source-receipt.json').read_text())
    if any(sha(ROOT/name)!=value for name,value in source_receipt['source_sha256'].items()):
        raise ValueError('Fixture source changed since SDK configure; reconfigure explicitly')
    commands = json.loads((build/'compile_commands.json').read_text())
    rows = [r for r in commands if Path(r['file']).name == 'spi_bus_lock.c']
    if len(rows) != 1 or Path(rows[0]['file']).resolve() != overlay:
        raise ValueError('Exactly one generated original-target SPI source required')
    config = (build/'sdkconfig').read_text()
    for line in ('CONFIG_SPI_MASTER_ISR_IN_IRAM=y', 'CONFIG_COMPILER_OPTIMIZATION_ASSERTIONS_ENABLE=y',
                 'CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ=240', 'CONFIG_FREERTOS_HZ=1000',
                 'CONFIG_ESP_INT_WDT=y', 'CONFIG_ESP_INT_WDT_TIMEOUT_MS=300',
                 'CONFIG_ESP_TASK_WDT_EN=y', 'CONFIG_ESP_TASK_WDT_TIMEOUT_S=10'):
        if line not in config.splitlines():raise ValueError('Required build setting missing')
    layout = json.loads((build/'flasher_args.json').read_text())
    image = bytearray(b'\xff' * 4194304);spans = []
    for offset, name in layout['flash_files'].items():
        path = (build/name).resolve()
        if not path.is_relative_to(build):raise ValueError('Flash input outside isolated build')
        raw = path.read_bytes();start = int(offset, 0);end = start+len(raw)
        if not 0 <= start < end <= len(image) or any(start < b and a < end for a,b in spans):
            raise ValueError('Flash component overlap/bounds')
        spans.append((start,end));image[start:end] = raw
    elf = build/'spi_lcd_handoff_probe.elf'
    output.mkdir(parents=True);(output/'flash.bin').write_bytes(image)
    (output/'fixture.elf').write_bytes(elf.read_bytes())
    receipt = {'profile':'lcd-fixture', 'flash_sha256':sha(output/'flash.bin'),
               'elf_sha256':sha(elf), 'overlay_sha256':GENERATED,
               'transport_sha256':sha(ROOT/'transport.json'), 'sdkconfig_sha256':sha(build/'sdkconfig'),
               'source_receipt':source_receipt,
               'scope':'Unqualified fixture build/package; no runtime or physical acceptance'}
    (output/'manifest.json').write_text(json.dumps(receipt,indent=2)+'\n')
    return receipt


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    print(json.dumps(package(a.build,a.output)))
