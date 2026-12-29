#!/usr/bin/env python3
"""One genuine NimBLE / GATT / standalone LCD controls witness.

UART0 carries only existing management commands. All keyboard, Consumer and
System input arrives through typed synthetic GATT notifications on UART2 H4.
The normal-ROM guest owns disposable flash; no device or installed QEMU use.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import socket
import subprocess
import threading
import time
import uuid

from hid_screen_pixels import Glyphs, compare_rows, read_surface
from test_bt_keyboard_chardev import QMP, sha
from test_esp32_idf6_compat import need

CONSUMER = [(0xe9, 'VOLUME UP'), (0xea, 'VOLUME DOWN'), (0xe2, 'MUTE'),
            (0xb6, 'PREVIOUS TRACK'), (0xb5, 'NEXT TRACK'), (0xb7, 'STOP'),
            (0xb0, 'PLAY'), (0xcd, 'PLAY/PAUSE'), (0x221, 'SEARCH'),
            (0x223, 'HOME'), (0x196, 'INTERNET BROWSER'), (0x18a, 'EMAIL')]
SYSTEM = [(1, 0x81, 'POWER DOWN'), (2, 0x82, 'SLEEP'), (4, 0x83, 'WAKE')]


def public_line(raw):
    text = re.sub(r'\x1b\[[0-9;]*m', '', raw.decode('ascii', errors='replace')).strip()
    patterns = (
        r'PMFIX v=1 ready=[01] result=-?\d+',
        r'PMBT READY v=1 commands=@BT_HELP',
        r'PMBT STATUS v=1 phase=\d+ error=\d+ adapter=[0-9A-F]{8} pairing=\d+ peers=\d+',
        r'PMBT LIST v=1 gen=\d+ count=\d+ selected=\d+ dropped=\d+',
        r'PMBT DEVICE gen=\d+ id=\d+ transport=BLE kind=(?:HID|INFO) rssi_valid=[01] rssi=-?\d+',
        r'PMBT END gen=\d+',
        r'PMBT QUEUED ok=[01]',
        r'PMBT RESULT action=\d+ ok=[01]',
        r'PMBT RESULT ok=0 reason=(?:STALE_VIEW|STALE_LIST)',
        r'PMBT ERROR reason=(?:SYNTAX|GAME_BUSY|LIST_REQUIRED|STALE_LIST|SCANNING|LIST_CHANGED)',
        r'PMKBD phase=\d+ health=[01] samples=\d+ edges=\d+ heap=\d+',
        r'PMHID status=\d+ health=[01] reports=\d+ unknown=\d+ bad=\d+ overflow=\d+',
        r'PM_BLE: (?:connect_status|disconnect_reason)=-?\d+',
        r'PM_BLE: security_status=-?\d+ lookup=-?\d+ encrypted=[01] authenticated=[01] bonded=[01] key_bytes=\d+ compatible=[01]',
    )
    for pattern in patterns:
        match = re.search(r'(?<!\S)' + pattern + r'$', text)
        if match:
            return (match[0] + '\n').encode('ascii')
    return None


class Console:
    def __init__(self, process, path, deadline):
        need(process.stdin is not None and process.stdout is not None, 'Owned UART0 pipes')
        self.process, self.path, self.deadline = process, path, deadline
        self.lock, self.eof = threading.Lock(), threading.Event()
        self.data, self.failure = bytearray(), None
        self.received = self.omitted = self.public = 0
        self.thread = threading.Thread(target=self.reader, daemon=True)
        self.thread.start()

    def reader(self):
        pending = bytearray()
        try:
            with self.path.open('xb') as log:
                while True:
                    data = os.read(self.process.stdout.fileno(), 4096)
                    if not data:
                        self.eof.set()
                        break
                    self.received += len(data)
                    need(self.received <= 2097152, 'Bounded total console stream')
                    pending.extend(data)
                    while b'\n' in pending:
                        raw, _, rest = pending.partition(b'\n')
                        pending = bytearray(rest)
                        safe = public_line(raw)
                        if safe is None:
                            self.omitted += 1
                        else:
                            with self.lock:
                                need(len(self.data) + len(safe) <= 524288, 'Bounded numeric receipts')
                                self.data.extend(safe)
                            log.write(safe)
                            self.public += 1
                    need(len(pending) <= 4096, 'Bounded partial console line')
        except BaseException as error:
            self.failure = dict(type=type(error).__name__, errno=getattr(error, 'errno', None),
                                winerror=getattr(error, 'winerror', None))

    def text(self):
        need(self.failure is None, 'Numeric console reader failure')
        with self.lock:
            return self.data.decode('ascii')

    def send(self, command):
        need(re.fullmatch(r'@BT (?:STATUS|LIST|SELECT 1|CONNECT 1)\n', command) is not None,
             'Management commands only; no UART input injection')
        data = command.encode('ascii')
        need(self.process.poll() is None, 'Owned guest alive before management')
        need(self.process.stdin.write(data) == len(data), 'Complete UART0 pipe write')
        self.process.stdin.flush()

    def wait(self, predicate, seconds, start=0):
        until = min(self.deadline, time.monotonic() + seconds)
        while True:
            result = predicate(self.text()[start:])
            if result:
                return result
            need(self.process.poll() is None, 'Guest stopped before observation')
            need(time.monotonic() < until, 'Bounded media observation deadline')
            time.sleep(.05)

    def status(self, predicate, seconds=60):
        until = min(self.deadline, time.monotonic() + seconds)
        while True:
            start = len(self.text())
            self.send('@BT STATUS\n')
            line = self.wait(lambda t: re.search(r'PMBT STATUS v=1 [^\n]+\n', t), 5, start)[0]
            fields = dict(re.findall(r'(phase|error|adapter|pairing|peers)=([0-9A-F]+)', line))
            need(fields['adapter'] == '00000000' and fields['error'] == '0',
                 'Real owner has no adapter or protocol error')
            if predicate(fields):
                return fields
            need(time.monotonic() < until, 'Bounded management phase deadline')
            time.sleep(.25)


def model_state(monitor):
    status = monitor.call('qom-get', path='/chardevs/bt', property='x-synthetic-status')
    need(status.startswith('synthetic-v4 scenario=confirm '), 'Exact named opt-in fixture')
    fields = {k: int(v) for k, v in re.findall(r'([a-z_]+)=(\d+)', status)}
    need(fields.get('fault') == 0, 'No synthetic transport fault')
    return fields


def run(args):
    out = args.out.resolve()
    need(not out.exists(), 'Fresh owned media output')
    out.mkdir(parents=True)
    helpers = [Path(__file__), *[Path(__file__).with_name(n) for n in
        ('hid_screen_pixels.py', 'test_bt_keyboard_chardev.py',
         'test_bt_profiles_chardev.py', 'test_esp32_idf6_compat.py')]]
    paths = [args.qemu, args.flash, args.glyph, *helpers,
             args.rom/'esp32-v3-rom.bin', args.rom/'esp32-v3-rom-app.bin']
    pins = {str(p.resolve()): sha(p) for p in paths}
    for label in ('qemu', 'flash', 'glyph'):
        need(pins[str(getattr(args, label).resolve())] == getattr(args, label+'_sha256'),
             'Exact frozen ' + label)
    need(args.flash.stat().st_size == 0x400000, 'Ordinary pristine 4-MiB flash')
    glyphs = Glyphs(args.glyph, args.glyph_sha256)
    flash = out/'flash.bin'
    shutil.copyfile(args.flash, flash)
    with socket.socket() as reserve:
        reserve.bind(('127.0.0.1', 0))
        port = reserve.getsockname()[1]
    name = 'hid-media-' + uuid.uuid4().hex
    argv = [str(args.qemu.resolve()), '-name', name, '-M', 'esp32,st7789=on,audiodev=quiet',
            '-smp', '2', '-audiodev', 'none,id=quiet', '-L', str(args.rom.resolve()),
            '-display', 'none', '-monitor', 'none', '-nic', 'none', '-S', '-no-reboot',
            '-global', 'driver=esp_soc.uart,property=fast-rx,value=on',
            '-drive', f'file={flash.as_posix()},if=mtd,format=raw',
            '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off',
            '-chardev', 'stdio,id=console,signal=off', '-serial', 'chardev:console',
            '-serial', 'null', '-chardev', 'bt-test,id=bt,profile=ble-hid-controls',
            '-serial', 'chardev:bt']
    (out/'argv.private.json').write_text(json.dumps(argv, indent=2)+'\n')
    result = dict(passed=False, normalRomMtd=True, genuineNimble=True, lcdPixelsRequired=True,
        fixture='ble-hid-controls', consoleBaud=115200, hciBaud=115200,
        inputInjection='GATT notifications only', firstPairingProven=False,
        radioOrCipherProven=False, physicalAccess=False, snapshots=[], injectedReports=0,
        consumerPairs=0, systemPairs=0, reconnect=False, quitAttempted=False,
        quitSucceeded=False, forcedCleanup=False, actualChildTerminal=None,
        consoleEof=False, readerJoined=False)
    monitor = console = process = None
    verified = False
    deadline = time.monotonic() + 600
    stage = 'launch'
    try:
        with (out/'qemu.stderr.private.log').open('xb') as stderr:
            process = subprocess.Popen(argv, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                stderr=stderr, bufsize=0, creationflags=subprocess.CREATE_NO_WINDOW)
        monitor = QMP(port)
        need(monitor.call('query-name').get('name') == name, 'Owned media QMP identity')
        verified = True
        console = Console(process, out/'console.log', deadline)
        monitor.call('cont')
        console.wait(lambda t: 'PMFIX v=1 ready=1 result=0\n' in t, 60)

        def connect():
            console.status(lambda row: row['phase'] == '3' and row['peers'] == '1', 60)
            start = len(console.text())
            console.send('@BT LIST\n')
            def listed(text):
                begin = re.search(r'PMBT LIST v=1 gen=(\d+) count=1 selected=1 dropped=0\n', text)
                if not begin:
                    return None
                gen = begin[1]
                return int(gen) if (f'PMBT END gen={gen}\n' in text and
                    re.search(r'PMBT DEVICE gen='+gen+r' id=1 transport=BLE kind=HID ', text)) else None
            generation = console.wait(listed, 10, start)
            for command, action in [('@BT SELECT 1\n', 7), ('@BT CONNECT 1\n', 3)]:
                start = len(console.text())
                console.send(command)
                console.wait(lambda t: 'PMBT QUEUED ok=1\n' in t and
                             f'PMBT RESULT action={action} ok=1\n' in t, 10, start)
            console.status(lambda row: row['phase'] == '10' and row['pairing'] == '0', 60)
            state = model_state(monitor)
            need(state.get('linked') == state.get('encrypted') == state.get('authenticated') == 1,
                 'Actual encrypted public-store admission')
            return generation

        def screen(label, expected, seconds=15):
            until = min(deadline, time.monotonic() + seconds)
            path = out/'capture.pending.ppm'
            while True:
                need(process.poll() is None, 'Owned guest alive before framebuffer capture')
                monitor.call('screendump', filename=str(path))
                mismatches = compare_rows(read_surface(path, 284), glyphs, expected)
                if not any(mismatches.values()):
                    final = out/(label+'.ppm')
                    need(not final.exists(), 'Unique accepted framebuffer capture')
                    path.replace(final)
                    result['snapshots'].append(dict(label=label, rows=sorted(expected),
                                                   mismatchedPixels=0, sha256=sha(final)))
                    return
                need(time.monotonic() < until, 'Expected actual LCD rows not observed')
                time.sleep(.1)

        def inject(kind, value):
            monitor.call('qom-set', path='/chardevs/bt', property='x-synthetic-'+kind, value=value)
            result['injectedReports'] += 1

        def reports_after(start, minimum, healthy=True):
            def received(text):
                for line in re.findall(r'PMHID [^\n]+\n', text):
                    row = {k:int(v) for k,v in re.findall(r'(\w+)=(\d+)', line)}
                    need(row['status'] == row['unknown'] == row['bad'] == row['overflow'] == 0,
                         'Real descriptor decoder has no rejected or overflowing reports')
                    if (not healthy or row['health'] == 1) and row['reports'] >= minimum:
                        return row
                return None
            return console.wait(received, 15, start)

        stage = 'genuine-host-discovery-and-admission'
        result['initialMenuGeneration'] = connect()
        screen('connected', {17:'CONSUMER PAGE 000C / HELD 0', 18:'PRESS --', 19:'RELEASE --',
                             20:'SYSTEM PAGE 0001 / HELD 0', 21:'PRESS --', 22:'RELEASE --'})
        start = len(console.text())
        baseline = reports_after(start, 0, healthy=False)['reports']
        stage = 'consumer-input-to-lcd'
        for selector, label in CONSUMER:
            event = f'000C:{selector:04X} {label}'
            inject('consumer', selector.to_bytes(2, 'little').hex(' '))
            screen(f'consumer-{selector:04x}-press', {17:'CONSUMER PAGE 000C / HELD 1', 18:'PRESS '+event})
            inject('consumer', '00 00')
            screen(f'consumer-{selector:04x}-release', {17:'CONSUMER PAGE 000C / HELD 0', 19:'RELEASE '+event})
            result['consumerPairs'] += 1
        stage = 'system-input-to-lcd'
        for mask, usage, label in SYSTEM:
            event = f'0001:{usage:04X} {label}'
            inject('system', f'{mask:02x}')
            screen(f'system-{usage:04x}-press', {20:'SYSTEM PAGE 0001 / HELD 1', 21:'PRESS '+event})
            inject('system', '00')
            screen(f'system-{usage:04x}-release', {20:'SYSTEM PAGE 0001 / HELD 0', 22:'RELEASE '+event})
            result['systemPairs'] += 1
        stage = 'existing-keyboard-control'
        inject('keys', '00 04 00 00 00 00 00')
        screen('keyboard-press', {3:'HELD KEYBOARD (1)', 4:'04:A(US) '})
        inject('keys', '00 00 00 00 00 00 00')
        screen('keyboard-release', {3:'HELD KEYBOARD (0)', 9:'LAST KEY RELEASE (1)', 10:'04:A(US) '})
        final = reports_after(start, baseline + result['injectedReports'])
        need(final['reports'] == baseline + result['injectedReports'], 'Exact genuine HID report delta')
        result['decodedReportDelta'] = final['reports'] - baseline
        stage = 'held-input-disconnect-clear'
        inject('consumer', 'e9 00')
        inject('system', '01')
        screen('held-before-disconnect', {17:'CONSUMER PAGE 000C / HELD 1',
            18:'PRESS 000C:00E9 VOLUME UP', 20:'SYSTEM PAGE 0001 / HELD 1', 21:'PRESS 0001:0081 POWER DOWN'})
        monitor.call('qom-set', path='/chardevs/bt', property='x-synthetic-disconnect', value=True)
        screen('disconnected-menu', {0:'BLUETOOTH LE / SELECT KEYBOARD',
            17:'', 18:'', 19:'', 20:'', 21:'', 22:''}, 30)
        need(model_state(monitor).get('linked') == 0, 'Actual remote-disconnect model state')
        # The disconnected application clears its models and displays the menu.
        # Reconnection must start with no stale Consumer/System edge or hold.
        stage = 'real-store-reconnect'
        result['reconnectMenuGeneration'] = connect()
        screen('reconnected-clear', {17:'CONSUMER PAGE 000C / HELD 0', 18:'PRESS --', 19:'RELEASE --',
            20:'SYSTEM PAGE 0001 / HELD 0', 21:'PRESS --', 22:'RELEASE --'})
        inject('consumer', 'e9 00')
        screen('reconnected-press', {17:'CONSUMER PAGE 000C / HELD 1', 18:'PRESS 000C:00E9 VOLUME UP'})
        inject('consumer', '00 00')
        screen('reconnected-release', {17:'CONSUMER PAGE 000C / HELD 0', 19:'RELEASE 000C:00E9 VOLUME UP'})
        result['reconnect'] = True
        result['finalModel'] = model_state(monitor)
        need(result['finalModel']['reports'] == result['injectedReports'], 'Exact accepted synthetic report count')
        result['protocolAndLcdPassed'] = True
    except BaseException as error:
        result['failureKind'], result['failureStage'] = type(error).__name__, stage
        trace = error.__traceback__
        while trace:
            if Path(trace.tb_frame.f_code.co_filename).name == Path(__file__).name:
                result['failureSourceLine'] = trace.tb_lineno
            trace = trace.tb_next
    finally:
        if verified and monitor is not None:
            try:
                result['collectedModel'] = model_state(monitor)
            except BaseException as error:
                result['modelReadErrorType'] = type(error).__name__
            result['quitAttempted'] = True
            try:
                monitor.call('quit')
                result['quitSucceeded'] = True
            except BaseException as error:
                result['quitErrorType'] = type(error).__name__
        if process is not None:
            try:
                result['actualChildTerminal'] = process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                result['forcedCleanup'] = True
                try:
                    process.kill()
                except BaseException as error:
                    result['processKillErrorType'] = type(error).__name__
                try:
                    result['actualChildTerminal'] = process.wait(timeout=5)
                except BaseException as error:
                    result['processWaitErrorType'] = type(error).__name__
            except BaseException as error:
                result['processWaitErrorType'] = type(error).__name__
            if console is not None:
                result['consoleEof'] = console.eof.wait(5)
                console.thread.join(5)
                result['readerJoined'] = not console.thread.is_alive()
                result['readerFailure'] = console.failure
                result['consoleReceivedBytes'] = console.received
            for stream in (process.stdin, process.stdout):
                try:
                    if stream is not None:
                        stream.close()
                except BaseException as error:
                    result['pipeCloseErrorType'] = type(error).__name__
        if monitor is not None:
            try:
                monitor.close()
            except BaseException as error:
                result['monitorCloseErrorType'] = type(error).__name__
        result['inputsUnchanged'] = all(Path(p).is_file() and sha(Path(p)) == value for p,value in pins.items())
        result['passed'] = bool(result.get('protocolAndLcdPassed') and result['inputsUnchanged'] and
            result['actualChildTerminal'] == 0 and result['quitSucceeded'] and result['consoleEof'] and
            result['readerJoined'] and not result.get('readerFailure') and not result['forcedCleanup'])
        (out/'report.json').write_text(json.dumps(result, indent=2)+'\n')
    return result['passed']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom', 'flash', 'glyph', 'out'):
        parser.add_argument('--'+name, type=Path, required=True)
    for name in ('qemu', 'flash', 'glyph'):
        parser.add_argument('--'+name+'-sha256', required=True)
    args = parser.parse_args()
    passed = run(args)
    print(json.dumps(dict(passed=passed)))
    return 0 if passed else 1


if __name__ == '__main__':
    raise SystemExit(main())
