"""Pure host protocol: strict case counts and a fixed no-audio/no-SD command."""
import json
import re
from pathlib import Path
from contract import check_done, load

FATAL = re.compile(r'Guru Meditation|assert failed|abort\(\)|stack overflow|Interrupt wdt timeout')
QEMU_SHA = 'b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf'


def done_record(text, case):
    if FATAL.search(text):
        raise RuntimeError('Fixture UART fatal; never accept a later reboot/DONE')
    matches = re.findall(r'^SPI_PROBE_DONE (\{[^\r\n]+\})\r?$', text, re.M)
    if not matches:
        return None
    if len(matches) != 1:
        raise ValueError('Duplicate terminal marker')
    record = json.loads(matches[0]);check_done(record, case)
    return record


def command(qemu, rom, flash, output, port):
    load()
    return [str(qemu), '-M', 'esp32,st7789=on,audiodev=probe_audio', '-smp', '2',
            '-accel', 'tcg,thread=single', '-icount', 'shift=3,align=off,sleep=off',
            '-L', str(rom), '-drive', 'file='+str(flash).replace(',', ',,')+',if=mtd,format=raw',
            '-snapshot', '-nic', 'none', '-display', 'none', '-monitor', 'none',
            '-serial', 'file:'+str(Path(output)/'uart.log'), '-audiodev', 'none,id=probe_audio',
            '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off']
