#!/usr/bin/env python3
"""Exact virtual-clock SDSPI deadlines, DMA, IRQ and synthetic-sector checks."""
import argparse
import hashlib
import json
from pathlib import Path
import queue
import statistics
import subprocess
import sys
import time

sys.dont_write_bytecode = True
import test_esp32_idf6_compat as common
from sdspi_fixture import make_image, payload_sector, DATA_LBA

SPI = 0x3ff65000
GPIO = 0x3ff44000


class VM(common.StoppedQTest):
    def __init__(self, command, folder):
        super().__init__(command, folder)
        self.deadline = time.monotonic() + 240
        self.irqs = []
        self.now = 0
        self.transfers = 0

    def command(self, command):
        common.need(not self.errors, str(self.errors))
        self.stdin_log.write((command + '\n').encode())
        self.stdin_log.flush()
        self.proc.stdin.write((command + '\n').encode())
        self.proc.stdin.flush()
        until = time.monotonic() + 5
        while time.monotonic() < until:
            try:
                line = self.responses.get(timeout=0.1)
            except queue.Empty:
                common.need(self.proc.poll() is None, 'Unexpected QEMU exit')
                continue
            if line.startswith('IRQ '):
                self.irqs.append(line)
                continue
            common.need(line == 'OK' or line.startswith('OK '), line)
            return line[2:].strip()
        raise RuntimeError('QTest response deadline: ' + command)

    def step(self, ns):
        self.now = int(self.command(f'clock_step {ns}'), 0)

    def transfer(self, tx, divider=4, dma=False, phases=None, full_duplex=True, busy_test=False):
        common.need(0 < len(tx) <= (4096 if dma else 64), 'Transfer size')
        self.write(SPI + 0x18, 0x80000000 if divider == 1 else
                   (divider - 1) << (18 if divider > 64 else 12))
        self.write(SPI + 0x34, 7)  # GPIO5 owns SD CS
        self.write(SPI + 0x1c, (1 << 27) | (1 << 28) | int(full_duplex) |
                   ((1 << 31) | (1 << 30) | (1 << 29) if phases else 0))
        self.write(SPI + 0x28, len(tx) * 8 - 1)
        self.write(SPI + 0x2c, len(tx) * 8 - 1)
        extra = 0
        if phases:
            self.write(SPI + 0x24, (phases[0] - 1) << 28 | 0xff)
            self.write(SPI + 0x20, (phases[1] - 1) << 26 | (phases[2] - 1))
            self.write(SPI + 4, 0xffffffff)
            extra = sum(phases)
        if dma:
            for address, data in ((0x3ffb1000, tx), (0x3ffb3000, b'\xa5' * len(tx))):
                self.command(f'write {address:#x} {len(data)} 0x{data.hex()}')
            for desc, data, receive in ((0x3ffb0000, 0x3ffb1000, False),
                                        (0x3ffb0010, 0x3ffb3000, True)):
                self.write(desc, (1 << 31) | (1 << 30) | len(tx) |
                           (0 if receive else len(tx) << 12))
                self.write(desc + 4, data)
                self.write(desc + 8, 0)
            self.write(SPI + 0x104, (1 << 29) | 0xb0000)
            self.write(SPI + 0x108, (1 << 29) | 0xb0010)
        else:
            for offset in range(0, len(tx), 4):
                self.write(SPI + 0x80 + offset,
                           int.from_bytes(tx[offset:offset + 4].ljust(4, b'\0'), 'little'))
        self.write(SPI + 0x38, 1 << 9)
        irq_start = len(self.irqs)
        self.write(SPI, 1 << 18)
        expected_ns = ((len(tx) * 8 * (1 if full_duplex else 2) + extra) * divider * 25 + 1) // 2
        common.need(self.read(SPI) == 1 << 18, 'CMD busy missing')
        common.need(self.read(SPI + 0x38) & 16 == 0, 'Early TRANS_DONE')
        common.need(self.read(SPI + 0xf8) != 0, 'Early idle FSM')
        if busy_test:
            original_clock = self.read(SPI + 0x18)
            self.write(SPI + 0x18, 0)
            self.write(SPI, 1 << 18)
            self.write(SPI + 0x38, (1 << 9) | 16)
            common.need(self.read(SPI + 0x18) == original_clock, 'Busy clock write changed transfer')
            common.need(self.read(SPI + 0x38) & 16 == 0, 'Guest forced early completion')
        self.step(expected_ns - 1)
        common.need(self.read(SPI + 0x38) & 16 == 0, 'Early completion at deadline-1')
        common.need('IRQ raise 0' not in self.irqs[irq_start:], 'Early IRQ')
        if dma:
            common.need(self.read(0x3ffb0010) & (1 << 31), 'Early DMA ownership')
            common.need(self.read(0x3ffb3000) == 0xa5a5a5a5, 'Early DMA data')
        else:
            common.need(self.read(SPI + 0x80) == int.from_bytes(tx[:4].ljust(4, b'\0'), 'little'),
                        'Early FIFO data')
        self.step(1)
        common.need(self.read(SPI) == 0, 'CMD did not clear')
        common.need(self.read(SPI + 0x38) & 16, 'Missing TRANS_DONE')
        common.need('IRQ raise 0' in self.irqs[irq_start:], 'Missing completion IRQ')
        self.transfers += 1
        if dma:
            common.need(not self.read(0x3ffb0010) & (1 << 31), 'DMA ownership retained')
            return bytes.fromhex(self.command(f'read 0x3ffb3000 {len(tx)}')[2:])
        return b''.join(self.read(SPI + 0x80 + i).to_bytes(4, 'little')
                        for i in range(0, len(tx), 4))[:len(tx)]

    def sd_command(self, cmd, arg=0):
        self.transfer(bytes([64 | cmd]) + arg.to_bytes(4, 'big') + b'\x95')
        response = self.transfer(b'\xff' * (7 if cmd in (8, 58) else 3))
        common.need(response[0] == 255 and response[1] != 255, f'CMD{cmd} response')
        return response[1:]

    def init_sd(self):
        self.command('irq_intercept_out /machine/soc/spi3 sysbus-irq')
        self.write(GPIO + 12, 1 << 5)
        common.need(self.sd_command(0)[0] == 1, 'CMD0')
        common.need(self.sd_command(8, 426)[1:5] == b'\0\0\x01\xaa', 'CMD8')
        for _ in range(20):
            self.sd_command(55)
            if self.sd_command(41, 0x40000000)[0] == 0:
                break
        else:
            raise RuntimeError('SD init')
        common.need(self.sd_command(58)[1] & 0x40 == 0, 'Fixture must be SDSC')
        common.need(self.sd_command(16, 512)[0] == 0, 'CMD16')


def summary(samples):
    ordered = sorted(samples)
    return dict(n=len(samples), mean=statistics.mean(samples),
                p95=ordered[(len(ordered) * 95 + 99) // 100 - 1],
                p99=ordered[(len(ordered) * 99 + 99) // 100 - 1], max=max(samples))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--qemu', required=True)
    parser.add_argument('--rom-dir', required=True)
    parser.add_argument('--out', required=True)
    args = parser.parse_args()
    folder = Path(args.out).resolve()
    folder.mkdir(parents=True, exist_ok=False)
    source = Path(__file__).resolve().parent.parent
    qemu = Path(args.qemu).resolve(strict=True)
    image = folder / 'public-fat16.img'
    fixture = make_image(image)
    flash = folder / 'synthetic-flash.bin'
    flash.write_bytes(b'\xff' * (4 * 1024 * 1024))
    props = dict(read_latency_ns=120000, sequential_read_latency_ns=30000,
                 read_jitter_ns=10000, read_tail_ns=200000, read_tail_ppm=100000,
                 latency_seed=7)
    command = [str(qemu), '-M', 'esp32,sdspi=on,sdspi-timing=on,audiodev=quiet',
               '-accel', 'qtest', '-L', str(Path(args.rom_dir).resolve()),
               '-drive', f'file={flash},if=mtd,format=raw,snapshot=on',
               '-drive', f'file={image},if=sd,format=raw,snapshot=on',
               '-nic', 'none', '-audiodev', 'none,id=quiet', '-display', 'none',
               '-serial', 'none', '-monitor', 'none', '-qtest', 'stdio', '-qtest-log', 'none']
    for key, value in props.items():
        command += ['-global', f'ssi-sd.{key.replace("_", "-")}={value}']
    inputs = [qemu, Path(__file__).resolve(), source / 'tools/sdspi_fixture.py',
              source / 'tools/test_esp32_idf6_compat.py']
    inputs += [source / name for name in ('hw/ssi/esp32_spi.c', 'hw/sd/ssi-sd.c',
               'include/hw/ssi/esp32_spi.h', 'hw/xtensa/esp32.c', 'hw/sd/sd.c', 'hw/ssi/ssi.c')]
    inputs += [Path(args.rom_dir).resolve() / name for name in
               ('esp32-v3-rom.bin', 'esp32-v3-rom-app.bin')]
    before = {str(p): common.fact(p) for p in inputs}
    report = dict(command=command, inputs=before, fixture=fixture, profile=props,
                  passed=False, virtual_clock='QTest clock_step; dummy CPUs execute no instructions', samples=[])
    vm = None
    try:
        vm = VM(command, folder)
        vm.init_sd()
        # Fractional-nanosecond rounding, FIFO, DMA, and frequency scaling.
        vm.write(GPIO + 8, 1 << 5)
        for divider in (1, 2, 4, 8, 200):
            for count, dma in ((1, False), (64, False), (512, True)):
                common.need(vm.transfer(b'\xff' * count, divider, dma) == b'\xff' * count,
                            'Deselected SD must remain idle')
        vm.transfer(b'\xff', 1, phases=(1, 3, 1), busy_test=True)
        vm.transfer(b'\xff' * 64, 2, full_duplex=False)
        vm.write(GPIO + 12, 1 << 5)
        rng = 7
        previous = None
        delays = []
        for mode in ('sequential', 'random'):
            for i in range(128):
                index = i if mode == 'sequential' else (i * 37 + 19) % 128
                lba = DATA_LBA + index
                base = 30000 if previous is not None and lba == previous + 1 else 120000
                rng = (rng * 1664525 + 1013904223) & 0xffffffff
                delay = base + rng % 10001
                rng = (rng * 1664525 + 1013904223) & 0xffffffff
                if rng % 1000000 < 100000:
                    delay += 200000
                common.need(vm.sd_command(17, lba * 512)[0] == 0, 'CMD17')
                # CMD response consumes 1200ns after command CRC. Poll token
                # in 400ns steps; assert exact ceil-to-poll deadline.
                start = vm.now - 1200
                common.need(vm.transfer(b'\xff') == b'\xff', 'Response/data gap')
                vm.step(delay - (vm.now - start) - 401)
                common.need(vm.transfer(b'\xff') == b'\xff', 'Early read token at deadline-1')
                common.need(vm.transfer(b'\xff') == b'\xfe', 'Missing ready read token')
                elapsed = vm.now - start
                common.need(delay <= elapsed < delay + 400, 'Read-access deadline')
                data = vm.transfer(b'\xff' * 512, dma=True)
                common.need(data == payload_sector(index), 'Sector bytes differ')
                vm.transfer(b'\xff' * 2)
                row = dict(mode=mode, index=index, programmed_ns=delay,
                           observed_token_ns=elapsed, sector_sha256=hashlib.sha256(data).hexdigest())
                report['samples'].append(row)
                delays.append(delay)
                previous = lba
        # Multi-block reads must prepare each next block independently, with
        # the sequential profile, and still accept CMD12 while waiting.
        common.need(vm.sd_command(18, DATA_LBA * 512)[0] == 0, 'CMD18')
        start = vm.now - 1200
        for index in range(3):
            rng = (rng * 1664525 + 1013904223) & 0xffffffff
            delay = (120000 if index == 0 else 30000) + rng % 10001
            rng = (rng * 1664525 + 1013904223) & 0xffffffff
            if rng % 1000000 < 100000:
                delay += 200000
            common.need(vm.transfer(b'\xff') == b'\xff', 'CMD18 preparation')
            vm.step(delay - (vm.now - start) - 401)
            common.need(vm.transfer(b'\xff') == b'\xff', 'Early CMD18 token')
            common.need(vm.transfer(b'\xff') == b'\xfe', 'Missing CMD18 token')
            common.need(vm.transfer(b'\xff' * 512, dma=True) == payload_sector(index),
                        'CMD18 sector bytes differ')
            vm.transfer(b'\xff' * 2)
            start = vm.now
        common.need(vm.sd_command(12)[0] == 0, 'CMD12 while next block pending')
        common.need(vm.transfer(b'\xff' * 64) == b'\xff' * 64, 'CMD12 failed to stop')
        report.update(transfers=vm.transfers, multi_block_sectors=3,
                      cmd12_during_latency=True,
                      programmed_ns={mode: summary([x['programmed_ns'] for x in report['samples']
                                                    if x['mode'] == mode])
                                     for mode in ('sequential', 'random')},
                      inputs_unchanged=before == {str(p): common.fact(p) for p in inputs})
        common.need(report['inputs_unchanged'], 'Inputs changed during test')
        common.need(common.fact(image)['sha256'] == fixture['image_sha256'], 'Image changed')
        for key, value in (('read-latency-ns', 1000000001),
                           ('sequential-read-latency-ns', 1000000001),
                           ('read-jitter-ns', 1000000001),
                           ('read-tail-ns', 1000000001), ('read-tail-ppm', 1000001)):
            invalid = [f'ssi-sd.{key}={value}' if item.startswith(f'ssi-sd.{key}=') else item
                       for item in command]
            result = subprocess.run(invalid, input=b'', stdout=subprocess.PIPE,
                                    stderr=subprocess.PIPE, timeout=5,
                                    creationflags=subprocess.CREATE_NO_WINDOW if sys.platform == 'win32' else 0)
            common.need(result.returncode != 0 and b'latency components must be' in result.stderr,
                        'Invalid property accepted: ' + key)
        report['property_limit_rejections'] = 5
        report['passed'] = True
    finally:
        if vm:
            vm.close()
            common.need(not vm.errors, str(vm.errors))
        (folder / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({key: report[key] for key in ('passed', 'transfers', 'programmed_ns')}))


if __name__ == '__main__':
    main()
