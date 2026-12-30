#!/usr/bin/env python3
"""Exercise ESP32 I2C0 and both CYD consoles with synthetic flash and no CPU."""

import argparse
from contextlib import closing
import hashlib
import json
from pathlib import Path
import subprocess
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_esp32_cyd_panel import Panel, check as check_panel
from test_esp32_idf6_compat import need
from test_esp32_keyboard_uart import QMP
from test_esp_modules import port


DEVICE = 'pcf8574-buttons'
UART_STATUS = 0x3ff4001c
START, WRITE, READ, STOP, END = (i << 11 for i in range(5))
CHECK_ACK, LAST_NACK, DONE = 1 << 8, 1 << 10, 1 << 31
END_DETECT, COMPLETE, ACK_ERR = 1 << 3, 1 << 7, 1 << 10
INTERRUPTS = END_DETECT | COMPLETE | ACK_ERR | (1 << 8) | (1 << 5)
KEYS = ('up', 'down', 'left', 'right', 'spc', 'u', 'p', 'esc')
CENTERS = ((118, 87), (118, 221), (51, 154), (185, 154),
           (681, 206), (587, 128), (304, 40), (464, 40))
RADII = (34, 34, 34, 34, 58, 43, 23, 23)
PAD_SIZE = (768, 300)


class Master:
    """Use the classic ESP32 APB write alias and DPORT reads, as IDF does."""

    ports = 1

    def __init__(self, vm, address, controller=0):
        self.vm = vm
        self.address = address
        self.base = (0x3ff53000, 0x3ff67000)[controller]
        self.tx_fifo = (0x6001301c, 0x6002701c)[controller]
        self.irq = 1 << (17 + controller)  # sources 49 and 50, word 1
        self.phases = 0

    def begin(self, *data):
        self.vm.write(self.base + 0x18, 3 << 12)
        self.vm.write(self.base + 0x18, 0)
        self.vm.write(self.base + 0x28, INTERRUPTS)
        for byte in data:
            self.vm.write(self.tx_fifo, byte)
        need((self.vm.read(self.base + 8) >> 18) & 63 == len(data), 'TX count')

    def phase(self, commands, expected, count=0, *, before_start=None, after_start=None):
        vm, base = self.vm, self.base
        for i, command in enumerate(commands):
            vm.write(base + 0x58 + 4 * i, command)
        if before_start:
            before_start()
        vm.write(base + 4, 0x30)  # master mode, TRANS_START
        need(vm.read(base + 4) == 0x10, 'TRANS_START clears')
        if after_start:
            after_start()
        raw = vm.read(base + 0x20)
        need(raw == expected and vm.read(base + 0x2c) == expected,
             f'interrupt {raw:#x}, expected {expected:#x}')
        for reg in (0x3ff000f0, 0x3ff000fc):
            need(vm.read(reg) & self.irq, 'missing interrupt matrix level')
        for i, command in enumerate(commands):
            executed = expected != ACK_ERR or i <= 1
            need(vm.read(base + 0x58 + 4 * i) == command | (DONE if executed else 0),
                 f'command {i} completion')
        status = vm.read(base + 8)
        need(bool(status & 16) == (expected == END_DETECT), 'BUS_BUSY')
        need((status >> 8) & 63 == count and (status >> 18) & 63 == 0,
             'RX and TX counts')
        vm.write(base + 0x24, expected)
        need(vm.read(base + 0x20) == vm.read(base + 0x2c) == 0, 'IRQ clear')
        for reg in (0x3ff000f0, 0x3ff000fc):
            need(not vm.read(reg) & self.irq, 'uncleared interrupt matrix level')
        self.phases += 1
        return bytes(vm.read(base + 0x1c) for _ in range(count))

    def probe(self, address, present):
        self.begin(address << 1)
        self.phase([START, WRITE | CHECK_ACK | 1, STOP], COMPLETE if present else ACK_ERR)
        if not present:
            self.phase([STOP], COMPLETE)

    def write(self, *data):
        self.begin(self.address << 1, *data)
        self.phase([START, WRITE | CHECK_ACK | (1 + len(data)), END], END_DETECT)
        self.phase([STOP], COMPLETE)

    def expect(self, value, count=1, *, empty_first=False):
        self.expect_bytes(bytes([value]) * count, empty_first=empty_first)

    def expect_bytes(self, expected, *, empty_first=False):
        count = len(expected)
        self.begin((self.address << 1) | 1)
        prefix = [START, WRITE | CHECK_ACK | 1]
        # Leave the bus open between END_DETECT and the independent STOP.
        data = b''
        if count > 1 or empty_first:
            segment = READ | (count - 1) | (LAST_NACK if empty_first else 0)
            data = self.phase(prefix + [segment, END], END_DETECT, count - 1)
            prefix = []
        data += self.phase(prefix + [READ | LAST_NACK | 1, END], END_DETECT, 1)
        self.phase([STOP], COMPLETE)
        need(data == expected, f'expected {expected.hex()}, got {data.hex()}')
        need(self.vm.read(UART_STATUS) & 255 == 0, 'keyboard leaked to UART0')


def pad_target(qmp):
    return {'device': getattr(qmp, 'device', DEVICE)}


def key(qmp, name, down, *, pad=False):
    event = {'type': 'key', 'data': {'down': down, 'key': {'type': 'qcode', 'data': name}}}
    qmp.execute('input-send-event', events=[event], **(pad_target(qmp) if pad else {}))


def pointer(qmp, point, down, button='left', lcd_width=None):
    size = (lcd_width, 284) if lcd_width else PAD_SIZE
    events = [{'type': 'abs', 'data': {'axis': axis, 'value': (v * 32767 + n - 2) // (n - 1)}}
              for axis, v, n in zip('xy', point, size)]
    events.append({'type': 'btn', 'data': {'button': button, 'down': down}})
    qmp.execute('input-send-event', events=events, **({} if lcd_width else pad_target(qmp)))


def screen(vm, qmp, tag, width=None):
    path = vm.folder / (tag + '.ppm')
    qmp.execute('screendump', filename=str(path), **({} if width else pad_target(qmp)))
    magic, size, depth, pixels = path.read_bytes().split(b'\n', 3)
    w, h = (width, 284) if width else PAD_SIZE
    need((magic, size, depth) == (b'P6', f'{w} {h}'.encode(), b'255')
         and len(pixels) == w * h * 3, 'console dimensions')
    return pixels


def check_switches(bus, qmp, case, idle):
    case['stage'] = 'input changes around TRANS_START'
    commands = [START, WRITE | CHECK_ACK | 1, READ | LAST_NACK | 1, END]

    def press_after_setup():
        key(qmp, 'w', True)
        need(bus.vm.read(bus.base + 8) == 1 << 18, 'key modified FIFO before START')
        need(bus.vm.read(bus.base + 0x20) == 0, 'key raised controller IRQ')
        for i, cmd in enumerate(commands):
            need(bus.vm.read(bus.base + 0x58 + i * 4) == cmd, 'premature DONE')

    def release_before_drain():
        key(qmp, 'w', False)
        key(qmp, 'spc', True)

    # The expander is sampled by READ. A later key must not replace the
    # queued byte or clear the pending END interrupt before the VM sees it.
    bus.begin((bus.address << 1) | 1)
    data = bus.phase(commands, END_DETECT, 1, before_start=press_after_setup,
                     after_start=release_before_drain)
    need(data == bytes([0xfe]), 'received byte did not reflect READ-time pins')
    bus.phase([STOP], COMPLETE)
    bus.expect(0xef)
    key(qmp, 'spc', False)
    bus.expect(0xff)
    case['ordered_reads'] = [0xfe, 0xef, 0xff]

    # A cyclic Gray code changes exactly one switch per step, including
    # the last release. Read more than once without sending another key.
    previous = 0
    seen = set()
    for n in range(1, 257):
        index = n & 255
        held = index ^ (index >> 1)
        changed = previous ^ held
        case['stage'] = f'held mask {held:#04x}'
        need(changed and not (changed & (changed - 1)), 'invalid switch step')
        key(qmp, KEYS[changed.bit_length() - 1], bool(held & changed))
        bus.expect(0xff ^ held, 3)
        seen.add(held)
        previous = held
    need(len(seen) == 256 and previous == 0, 'incomplete switch sweep')
    case['input_masks'] = len(seen)

    for pin, name in enumerate(KEYS):
        case['stage'] = f'overlapping key and mouse on P{pin}'
        low = 0xff ^ (1 << pin)
        key(qmp, name, True)
        pointer(qmp, CENTERS[pin], True)
        key(qmp, name, False)
        bus.expect(low)
        key(qmp, name, True)
        key(qmp, name, True)  # autorepeat must not add a second hold
        pointer(qmp, (0, 0), False)
        bus.expect(low)
        key(qmp, name, False)
        bus.expect(0xff)
    case['overlap_pins'] = len(KEYS)

    # Each source must keep FIRE asserted when released last. Include
    # autorepeat, a drag across another switch and a late duplicate up.
    sources = ('spc', 'ret', 'kp_enter', 'left', 'middle', 'right')

    def fire(name, down):
        if name in sources[:3]:
            key(qmp, name, down)
        else:
            pointer(qmp, CENTERS[4] if down else CENTERS[5], down, name)

    for last in sources:
        case['stage'] = f'last FIRE source {last}'
        for name in sources:
            fire(name, True)
        key(qmp, 'spc', True)
        pointer(qmp, CENTERS[5], True, 'middle')
        key(qmp, 'f8', True)
        key(qmp, 'f8', False)
        bus.expect(0xef)
        for name in sources:
            if name != last:
                fire(name, False)
                fire(name, False)
                bus.expect(0xef)
        fire(last, False)
        bus.expect(0xff)
    case['fire_last_sources'] = len(sources)

    # Both press and release reach I2C even without an intervening paint.
    case['stage'] = 'rapid alternate key ordering'
    for pin, alias in enumerate(('w', 's', 'a', 'd')):
        for first, last in ((KEYS[pin], alias), (alias, KEYS[pin])):
            key(qmp, first, True)
            key(qmp, last, True, pad=True)
            key(qmp, first, False)
            bus.expect(0xff ^ (1 << pin))
            key(qmp, last, False, pad=True)
            bus.expect(0xff)

    case['stage'] = 'diagonal and fire, independent releases'
    for name, down, expected in [('w', True, 0xfe), ('a', True, 0xfa),
                                 ('spc', True, 0xea), ('a', False, 0xee),
                                 ('w', False, 0xef), ('spc', False, 0xff)]:
        key(qmp, name, down)
        bus.expect(expected, 3)
        pixels = screen(bus.vm, qmp, f'chord-{expected:02x}')
        for pin in range(8):
            offset = (177 * PAD_SIZE[0] + 272 + 32 * pin) * 3
            color = idle[offset:offset+3] if expected & (1 << pin) else b'\xff\xdf\x8a'
            need(pixels[offset:offset+3] == color, f'stale indicator P{pin}')
    need(pixels == idle, 'chord release left stale controller pixels')


def check_outputs(vm, case):
    """Use eight QTest receivers on an expander with no button wiring."""
    device = '/machine/peripheral/pcf-output'
    bus = Master(vm, 0x20)
    case['stage'] = 'standalone output expander'
    bus.probe(0x20, True)
    bus.probe(0x21, False)
    Master(vm, 0x20, 1).probe(0x20, False)
    bus.expect(0xff)
    # QTest starts its edge detectors at zero. Establish a known low
    # baseline on the device too, before connecting any receivers.
    bus.write(0)
    bus.expect(0)
    vm.command(f'irq_intercept_out {device}')
    previous = 0
    transitions = [0] * 8

    # StoppedQTest flushes the raw stream before returning each OK. Its
    # synchronous command API skips the asynchronous GPIO notifications.
    with (vm.folder / 'qtest-received.bin').open('rb') as trace:
        def send(*values, external=0xff):
            nonlocal previous
            expected = [[] for _ in range(8)]
            for value in values:
                actual = value & external
                for pin in range(8):
                    bit = 1 << pin
                    if (previous ^ actual) & bit:
                        expected[pin].append(b'raise' if actual & bit else b'lower')
                previous = actual
            bus.write(*values)
            bus.expect(previous, 2)
            observed = [[] for _ in range(8)]
            for line in trace.read().splitlines():
                if line.startswith(b'IRQ '):
                    _, edge, number = line.split()
                    pin = int(number)
                    need(0 <= pin < 8, 'unexpected output index')
                    observed[pin].append(edge)
                    transitions[pin] += 1
            # Pin order within one byte is immaterial. In a burst each
            # individual pin must still carry the entire sequence.
            need(observed == expected, f'GPIO events for {values}: {observed} != {expected}')

        send(0xff)
        for value in range(256):
            case['stage'] = f'output byte {value:#04x}'
            send(value)
        case['output_bytes'] = 256
        case['stage'] = 'repeated and alternating data in one transfer'
        send(0x55, 0x55, 0xaa, 0xaa, 0x00, 0xff, 0x00)
        case['stage'] = 'external sink on released P0'
        vm.command(f'set_irq_in {device} unnamed-gpio-in 0 0')
        send(0xff, external=0xfe)
        send(0x00, external=0xfe)
        vm.command(f'set_irq_in {device} unnamed-gpio-in 0 1')
        bus.expect(0x00)  # removing the sink cannot override the latch
        send(0xff)
    case['output_transitions'] = transitions
    case['i2c0_phases'] = bus.phases


def exercise(vm, qmp, mode, address, case):
    bus = Master(vm, address)
    case['stage'] = 'addresses'
    bus.probe(0x48, True)  # original TMP105
    bus.probe(address ^ 1, False)
    Master(vm, address, 1).probe(address, False)
    if address != 0x20:
        bus.probe(0x20, False)
    bus.probe(address, True)
    case['stage'] = 'latch'
    bus.expect(0xff)
    bus.write(0xff)
    bus.expect(0xff, empty_first=True)
    bus.write(0x00, 0xf7, 0xfd)
    bus.expect(0xfd, 4)
    key(qmp, 'up', True)
    bus.expect(0xfc)
    bus.write(0xff)
    bus.expect(0xfe)
    key(qmp, 'up', False)
    bus.expect(0xff)
    # Also cover a contiguous write/restart/read transaction without STOP.
    bus.begin(address << 1, 0x5a, (address << 1) | 1)
    commands = [START, WRITE | CHECK_ACK | 2, START, WRITE | CHECK_ACK | 1,
                READ | 2, READ | LAST_NACK | 1, STOP]
    need(bus.phase(commands, COMPLETE, 3) == b'\x5a' * 3, 'repeated START')
    bus.write(0xff)
    check_controls(bus, qmp, mode, case)


def check_controls(bus, qmp, mode, case):
    """Drive the same CYD switches with either expander on I2C0."""
    vm = bus.vm
    width = 240 if mode == 'square' else 320
    case['stage'] = 'console routing'
    idle = screen(vm, qmp, 'idle')
    lcd = screen(vm, qmp, 'lcd-before', width)
    if mode == 'legacy' and bus.address == 0x20:
        check_switches(bus, qmp, case, idle)
    for i, (name, point) in enumerate(zip(KEYS, CENTERS)):
        case['stage'] = 'pin ' + str(i)
        bit = 1 << i
        key(qmp, name, True, pad=bool(i % 2))
        bus.expect(0xff ^ bit)
        key(qmp, name, False, pad=bool(i % 2))
        bus.expect(0xff)
        pointer(qmp, point, True)
        bus.expect(0xff ^ bit)
        active = screen(vm, qmp, f'pin-{i}')
        offset = (177 * PAD_SIZE[0] + 272 + 32 * i) * 3
        need(active[offset:offset+3] == b'\xff\xdf\x8a', 'active pin indicator')
        pointer(qmp, (2, 2), False)
        bus.expect(0xff)
        x, y = point
        r = RADII[i]
        edge = (y * PAD_SIZE[0] + x + r) * 3
        need(idle[edge:edge+3] == b'\x26\x36\x4a', 'cap perimeter')
        pointer(qmp, (x + r, y), True)
        bus.expect(0xff ^ bit)
        pointer(qmp, (x + r, y), False)
        # Outside the circle but inside its enclosing square.
        pointer(qmp, (x + r - 1, y + r - 1), True)
        bus.expect(0xff)
        pointer(qmp, (x + r - 1, y + r - 1), False)
    case['stage'] = 'chords and capture'
    key(qmp, 'w', True)
    key(qmp, 'up', True)
    key(qmp, 'w', False)
    key(qmp, 'a', True)
    key(qmp, 'spc', True)
    pointer(qmp, CENTERS[4], True)
    pointer(qmp, CENTERS[4], False)
    bus.expect(0xea)
    for name in ('up', 'a', 'spc'):
        key(qmp, name, False)
    bus.expect(0xff)
    for name in KEYS:
        key(qmp, name, True)
    bus.expect(0x00)
    for name in KEYS:
        key(qmp, name, False)
    for name in ('w', 's', 'a', 'd', 'ret', 'kp_enter', 'spc', 'spc', 'x'):
        key(qmp, name, True)
    bus.expect(0xe0)
    for name in ('s', 'd', 'spc', 'ret', 'x'):
        key(qmp, name, False)
    bus.expect(0xea)
    pointer(qmp, CENTERS[4], True)
    pointer(qmp, CENTERS[5], True, 'right')
    for name in ('w', 'a', 'kp_enter'):
        key(qmp, name, False)
    bus.expect(0xcf)
    pointer(qmp, (0, 0), False)
    bus.expect(0xdf)
    pointer(qmp, (0, 0), False, 'right')
    pointer(qmp, (118, 154), True)  # gap inside the directional pad
    bus.expect(0xff)
    pointer(qmp, (118, 154), False)
    need(screen(vm, qmp, 'pad-released') == idle, 'button display stuck')
    need(screen(vm, qmp, 'lcd-after', width) == lcd, 'button events changed LCD')
    case['stage'] = 'HOLD and reset'
    hold = (170 if width == 240 else 226, 260)
    key(qmp, 'esc', True)
    pointer(qmp, CENTERS[4], True)
    bus.expect(0x6f)
    for down in (True, False):
        pointer(qmp, hold, down, lcd_width=width)
    key(qmp, 'w', True)
    bus.expect(0xff)
    for down in (True, False):
        pointer(qmp, hold, down, lcd_width=width)
    bus.expect(0xff)
    key(qmp, 'p', True)
    pointer(qmp, CENTERS[0], True)
    bus.expect(0xbe)
    bus.write(*bytes(bus.ports))
    bus.expect_bytes(bytes(bus.ports))
    qmp.execute('system_reset')
    for _ in range(100):
        if vm.read(bus.base + 4) == 0:
            break
        vm.command('clock_step 1000000')
    need(vm.read(bus.base + 4) == 0, 'system reset did not arrive')
    bus.expect(0xff)
    need(screen(vm, qmp, 'after-reset') == idle, 'inputs survived reset')
    # A late release after reset cannot undo another source's new hold.
    pointer(qmp, CENTERS[6], True)
    key(qmp, 'p', False)
    bus.expect(0xbf)
    pointer(qmp, (0, 0), False)
    bus.expect(0xff)
    key(qmp, 'p', True)
    bus.expect(0xbf)
    qmp.execute('stop')
    qmp.execute('cont')
    bus.expect(0xff)
    case['stage'] = 'existing panel regression'
    check_panel(vm, qmp, mode, 0)
    bus.expect(0xff)
    case['i2c0_phases'] = bus.phases


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for flag in ('qemu', 'rom-dir', 'out'):
        parser.add_argument('--' + flag, type=Path, required=True)
    parser.add_argument('--device-module', type=Path)
    args = parser.parse_args()
    qemu, rom, out = args.qemu.resolve(), args.rom_dir.resolve(), args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    flash = out / 'synthetic-flash.bin'
    flash.write_bytes(b'\xff' * (4 * 1024 * 1024))
    base = [str(qemu), '-L', str(rom), '-accel', 'qtest',
            '-drive', f'file={flash},if=mtd,format=raw,snapshot=on', '-display', 'none',
            '-serial', 'none', '-monitor', 'none', '-nic', 'none', '-qtest', 'stdio',
            '-qtest-log', 'none', '-M']
    library = args.device_module.resolve() if args.device_module else None
    if library:
        base[1:1] = ['-device-module', 'file=' + str(library).replace(',', ',,')]
    sources = ('hw/xtensa/esp32.c', 'hw/xtensa/Kconfig', 'hw/input/esp32_buttons.c',
               'hw/input/meson.build', 'hw/display/st7789.c', 'hw/gpio/pcf8574.c',
               'hw/i2c/esp32_i2c.c', 'include/hw/i2c/esp32_i2c.h', 'hw/i2c/core.c',
               'ui/console.c', 'ui/sdl2.c', 'ui/input.c', 'ui/vgafont.h',
               'include/ui/console.h', 'include/ui/sdl2.h', 'tools/test_esp32_pcf8574.py',
               'tools/test_esp32_keyboard_uart.py', 'tools/test_esp32_idf6_compat.py',
               'tools/test_esp32_cyd_panel.py', 'tools/test_esp_modules.py')
    root = Path(__file__).resolve().parents[1]
    report = {'passed': False, 'qemu_sha256': digest(qemu), 'flash_sha256': digest(flash),
              'source_sha256': {p: digest(root / p) for p in sources}, 'cases': []}
    if library:
        report['device_module_sha256'] = digest(library)
    try:
        enabled = 'esp32,st7789=on,pcf8574-buttons=on'
        bad = [('esp32,pcf8574-buttons=on', b'pcf8574-buttons requires'),
               (enabled + ',modular=on', b'pcf8574-buttons requires')]
        bad += [(enabled + f',pcf8574-addr={addr:#x}', b'pcf8574-addr must be')
                for addr in (0x1f, 0x28, 0x37, 0x40)]
        for machine, error in bad:
            case = {'machine': machine, 'stage': 'reject'}
            report['cases'].append(case)
            result = subprocess.run(base + [machine], input=b'', capture_output=True, timeout=5)
            need(result.returncode != 0 and error in result.stderr, 'invalid option accepted')
            case['passed'] = True
        for mode, addr, machine in [
                ('disabled', None, 'esp32,st7789=on'),
                ('legacy', 0x20, enabled),
                ('square', 0x20, enabled + ',st7789-square=on'),
                ('square', 0x27, enabled + ',st7789-square=on,pcf8574-addr=0x27'),
                ('ili9341', 0x38, 'esp32,ili9341=on,pcf8574-buttons=on,pcf8574-addr=0x38'),
                ('legacy', 0x3f, enabled + ',pcf8574-addr=0x3f')]:
            folder = out / f'{mode}-{addr}'
            folder.mkdir()
            case = {'machine': machine, 'stage': 'launch'}
            report['cases'].append(case)
            p = port()
            command = base + [machine, '-qmp', f'tcp:127.0.0.1:{p},server=on,wait=off']
            with closing(Panel(command, folder)) as vm:
                need(vm.read(UART_STATUS) & 255 == 0, 'nonempty UART')
                with closing(QMP(p)) as qmp:
                    if addr is None:
                        case['stage'] = 'old UART'
                        Master(vm, 0x20).probe(0x20, False)
                        key(qmp, 'spc', True)
                        key(qmp, 'spc', False)
                        need(vm.read(UART_STATUS) & 255 == 1 and vm.read(0x3ff40000) == 32,
                             'no-PCF UART control')
                    else:
                        exercise(vm, qmp, mode, addr, case)
            need(not vm.errors, 'QTest cleanup failure')
            case['passed'] = True
        machine = 'esp32,modular=on'
        device = 'pcf8574,id=pcf-output,bus=/i2c0/i2c,address=0x20'
        case = {'machine': machine, 'device': device, 'stage': 'launch'}
        report['cases'].append(case)
        folder = out / 'outputs'
        folder.mkdir()
        with closing(Panel(base + [machine, '-device', device], folder)) as vm:
            check_outputs(vm, case)
        need(not vm.errors, 'output fixture cleanup failure')
        case['passed'] = True
        report['passed'] = True
    except Exception as exc:
        report['failure_type'] = type(exc).__name__
        raise
    finally:
        report['unchanged'] = (report['qemu_sha256'] == digest(qemu)
                               and report['flash_sha256'] == digest(flash))
        if library:
            report['unchanged'] &= report['device_module_sha256'] == digest(library)
        report['passed'] &= report['unchanged']
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    need(report['passed'], 'inputs changed')
    print('PASS', len(report['cases']), 'PCF8574 configurations')


if __name__ == '__main__':
    main()
