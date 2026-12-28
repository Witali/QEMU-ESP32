#!/usr/bin/env python3
"""Finite normal-ROM/raw-MTD genuine NimBLE firmware admission witness.

Five fresh disposable guest stores, public synthetic fixture only. No radio,
real input, first pairing, cipher test, installation or SDK mutation.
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

from test_bt_keyboard_chardev import QMP, sha
from test_esp32_idf6_compat import need


def free_port():
    with socket.socket() as reserve:
        reserve.bind(('127.0.0.1', 0))
        return reserve.getsockname()[1]


def public_console_line(raw):
    """Persist only declared numeric receipts and the assertion identity.

    Panic register/stack dumps and unknown SDK logs stay out of durable logs.
    The bounded in-memory console still supplies the observation predicates.
    """
    text = re.sub(r'\x1b\[[0-9;]*m', '', raw.decode('ascii', errors='replace')).strip()
    patterns = (
        r'BLE-GUEST phase=[A-Z_]{1,24}(?: (?:error|peers|reports|bad|press|release|modifier|healthy|held|held_modifier|query)=\d+)+',
        r'BLE-GUEST transport=nimble-uart2 synthetic-store-only start=-?\d+ policy=(?:Strict|Compatible)',
        r'BLE-GUEST fixture=[0-4] result=-?\d+',
        r'BLE-GUEST (?:console-error|restore)=-?\d+',
        r'BLE-GUEST (?:scan|connect|disconnect)=[01]',
        r'PM_BLE: (?:connect_status|disconnect_reason)=-?\d+',
        r'PM_BLE: security_status=-?\d+ lookup=-?\d+ encrypted=[01] authenticated=[01] bonded=[01] key_bytes=\d+ compatible=[01]',
    )
    for pattern in patterns:
        match = re.search(r'(?<!\S)' + pattern + r'$', text)
        if match:
            return (match[0] + '\n').encode('ascii')
    if re.search(r'assert failed: hci_h4_sm_rx hci_h4\.c:\d+ \(rc >= 0\)$', text):
        return b'BLE-CONSOLE assertion=hci_h4_sm_rx file=hci_h4.c\n'
    return None


class Console:
    def __init__(self, port, path, process=None):
        self.process, self.socket = process, None
        if process is None:
            deadline = time.monotonic() + 5
            while True:
                try:
                    self.socket = socket.create_connection(('127.0.0.1', port), 1)
                    break
                except OSError:
                    need(time.monotonic() < deadline, 'Console connection deadline')
                    time.sleep(.02)
            self.socket.settimeout(.2)
        else:
            need(process.stdin is not None and process.stdout is not None, 'Owned stdio pipes')
        self.lock = threading.Lock()
        self.data, self.stop, self.failure = bytearray(), threading.Event(), None
        self.eof = threading.Event()
        self.query_sent = self.query_completed = 0
        self.query_epoch = 0
        self.received_bytes = self.public_lines = self.omitted_lines = 0
        self.path = path
        self.thread = threading.Thread(target=self.reader, daemon=True)
        self.thread.start()

    def reader(self):
        pending = bytearray()
        try:
            with self.path.open('xb') as log:
                try:
                    while not self.stop.is_set():
                        try:
                            data = (self.socket.recv(4096) if self.socket else
                                    os.read(self.process.stdout.fileno(), 4096))
                        except socket.timeout:
                            continue
                        if not data:
                            self.eof.set()
                            break
                        self.received_bytes += len(data)
                        with self.lock:
                            need(len(self.data) + len(data) <= 262144, 'Bounded guest console')
                            self.data.extend(data)
                        pending.extend(data)
                        while b'\n' in pending:
                            line, _, rest = pending.partition(b'\n')
                            pending = bytearray(rest)
                            public = public_console_line(line)
                            if public is None:
                                self.omitted_lines += 1
                            else:
                                log.write(public)
                                self.public_lines += 1
                finally:
                    log.write(f'BLE-CONSOLE receivedBytes={self.received_bytes} publicLines={self.public_lines} omittedLines={self.omitted_lines} partialLine={int(bool(pending))}\n'.encode('ascii'))
        except Exception as error:
            self.failure = {'type': type(error).__name__, 'errno': getattr(error, 'errno', None),
                            'winerror': getattr(error, 'winerror', None)}

    def text(self):
        need(self.failure is None, 'Console reader: ' + str(self.failure))
        with self.lock:
            return bytes(self.data).decode('utf-8', errors='replace')

    def send(self, command):
        data = command.encode('ascii')
        if self.socket:
            self.socket.sendall(data)
        else:
            need(self.process.stdin.write(data) == len(data), 'Complete bounded console pipe write')
            self.process.stdin.flush()

    def wait(self, predicate, seconds, start=0):
        deadline = time.monotonic() + seconds
        while True:
            text = self.text()[start:]
            value = predicate(text)
            if value:
                return value
            need(time.monotonic() < deadline, 'Guest observation deadline')
            time.sleep(.05)

    def receipt(self, predicate, seconds=30, start=0):
        deadline = time.monotonic() + seconds
        while True:
            need(self.query_sent == self.query_completed, 'Only one outstanding console query')
            self.query_sent += 1
            self.send('q')
            row = self.wait_query(self.query_sent, min(3, max(.01, deadline-time.monotonic())), start)
            if predicate(row):
                return row
            need(time.monotonic() < deadline, 'Guest receipt deadline')
            time.sleep(.25)

    def wait_query(self, sequence, seconds, start=0):
        def select(text):
            # A TCP chunk ending halfway through a receipt is not an observation.
            for line in re.findall(r'BLE-GUEST phase=[^\r\n]+\r?\n', text):
                values = dict(item.split('=', 1) for item in line.split()[1:])
                if int(values['query']) == sequence:
                    return values
            return None
        row = self.wait(select, seconds, max(start, self.query_epoch))
        self.query_completed = sequence
        return row

    def drain_queries(self):
        if self.query_completed != self.query_sent:
            self.wait_query(self.query_sent, 3)

    def reset_queries(self, start):
        self.query_sent = self.query_completed = 0
        self.query_epoch = start

    def close(self):
        self.stop.set()
        try:
            if self.socket:
                self.socket.shutdown(socket.SHUT_RDWR)
            else:
                self.process.stdin.close()
        except OSError:
            pass
        self.thread.join(2)
        if self.socket:
            self.socket.close()
        elif not self.thread.is_alive():
            self.process.stdout.close()
        need(not self.thread.is_alive(), 'Joined console reader')


def run_case(qemu, rom, base, folder, fixture, diagnostic_initial=False, fast_rx='on', security_policy='Strict', console_transport='tcp'):
    folder.mkdir()
    flash = folder/'flash.bin'
    shutil.copyfile(base, flash)
    monitor_port, console_port = free_port(), free_port()
    name = 'ble-firmware-' + uuid.uuid4().hex
    need(monitor_port != console_port, 'Distinct local endpoints')
    argv = [str(qemu), '-name', name, '-M', 'esp32,audiodev=quiet', '-audiodev', 'none,id=quiet',
            '-L', str(rom), '-display', 'none', '-monitor', 'none', '-nic', 'none',
            '-S', '-no-reboot', '-global', f'driver=esp_soc.uart,property=fast-rx,value={fast_rx}',
            '-drive', f'file={flash.as_posix()},if=mtd,format=raw',
            '-qmp', f'tcp:127.0.0.1:{monitor_port},server=on,wait=off']
    if console_transport == 'stdio':
        argv += ['-chardev', 'stdio,id=console,signal=off', '-serial', 'chardev:console']
    else:
        argv += ['-serial', f'tcp:127.0.0.1:{console_port},server=on,wait=off']
    argv += ['-serial', 'null', '-chardev', 'bt-test,id=bt,profile=ble-keyboard',
             '-serial', 'chardev:bt']
    (folder/'argv.json').write_text(json.dumps(argv, indent=2) + '\n')
    result = {'passed': False, 'fixture': fixture, 'normalRomMtd': True,
              'initialFlashSHA256': sha(flash), 'hostAdmissionOnly': True,
              'diagnosticInitialOnly': diagnostic_initial, 'securityPolicy': security_policy,
              'fastRx': fast_rx, 'uartCounterfactual': fast_rx == 'off',
              'consoleTransport': console_transport}
    monitor, console, process = None, None, None
    natural, verified_monitor = False, False
    result.update(quitAttempted=False, quitSucceeded=False, forcedCleanup=False)
    with (folder/'qemu.stderr').open('xb') as stderr:
        try:
            pipe_console = console_transport == 'stdio'
            process = subprocess.Popen(argv,
                stdin=subprocess.PIPE if pipe_console else subprocess.DEVNULL,
                stdout=subprocess.PIPE if pipe_console else subprocess.DEVNULL, bufsize=0,
                stderr=stderr, creationflags=subprocess.CREATE_NO_WINDOW)
            monitor = QMP(monitor_port)
            need(monitor.call('query-name').get('name') == name, 'Exact owned firmware monitor identity')
            verified_monitor = True
            need(process.poll() is None, 'Owned guest is alive before mutation')
            console = Console(console_port, folder/'console.log', process if pipe_console else None)
            monitor.call('cont')
            console.wait(lambda text: 'synthetic-store-only start=0 policy=' + security_policy in text, 30)
            console.receipt(lambda row: row['phase'] == 'READY', 30)
            console.send(str(fixture))
            console.wait(lambda text: f'fixture={fixture} result=0' in text, 10)
            console.send('s')
            console.wait(lambda text: 'BLE-GUEST scan=1' in text, 10)
            console.receipt(lambda row: row['phase'] == 'SELECT' and int(row['peers']) == 1, 35)
            start = len(console.text())
            console.send('c')
            console.wait(lambda text: 'BLE-GUEST connect=1' in text, 10, start)
            if fixture == 0 or (security_policy == 'Compatible' and fixture == 3):
                console.receipt(lambda row: row['phase'] == 'CONNECTED', 60, start)
                states = [('02 04 00 00 00 00 00', 1, 1, 1, 1),
                          ('00 00 00 00 00 00 00', 2, 0, 0, 1),
                          ('02 00 00 00 00 00 00', 3, 0, 1, 2),
                          ('00 00 00 00 00 00 00', 4, 0, 0, 2)]
                receipts = []
                for keys, reports, held, modifier, count in states:
                    start = len(console.text())
                    monitor.call('qom-set', path='/chardevs/bt', property='x-synthetic-keys', value=keys)
                    receipts.append(console.receipt(lambda row: int(row['reports']) == reports and
                        row['healthy'] == '1' and int(row['held']) == held and
                        int(row['held_modifier']) == modifier and int(row['modifier']) == count,
                        20, start))
                need(receipts[-1]['press'] == '1' and receipts[-1]['release'] == '1' and
                     receipts[-1]['bad'] == '0', 'Actual decoder press/release/modifier admission')
                start = len(console.text())
                monitor.call('qom-set', path='/chardevs/bt', property='x-synthetic-keys',
                             value='02 04 00 00 00 00 00')
                result['heldBeforeRemoteDisconnect'] = console.receipt(lambda row:
                    row['reports'] == '5' and row['healthy'] == '1' and
                    row['held'] == '1' and row['held_modifier'] == '1', 20, start)
                start = len(console.text())
                monitor.call('qom-set', path='/chardevs/bt', property='x-synthetic-disconnect', value=True)
                result['disconnected'] = console.receipt(lambda row: row['phase'] == 'READY' and
                    row['healthy'] == '0' and row['held'] == '0' and row['held_modifier'] == '0', 20, start)
                result['input'] = receipts
                if not diagnostic_initial and fixture == 0:
                    start = len(console.text())
                    # -no-reboot also covers QMP reset in this QEMU version. Change
                    # only the explicit reset action, then restore fail-stop policy.
                    monitor.call('set-action', reboot='reset')
                    monitor.call('system_reset')
                    console.wait(lambda text: 'synthetic-store-only start=0' in text, 30, start)
                    console.reset_queries(start)
                    result['reset'] = console.receipt(lambda row: row['phase'] == 'READY' and
                        row['reports'] == '0' and row['healthy'] == '0' and
                        row['held'] == '0' and row['held_modifier'] == '0', 30, start)
                    monitor.call('set-action', reboot='shutdown')
                    console.send('r')
                    console.wait(lambda text: 'BLE-GUEST restore=0' in text, 10, start)
                    console.send('s')
                    console.receipt(lambda row: row['phase'] == 'SELECT' and row['peers'] == '1', 35, start)
                    start = len(console.text())
                    console.send('c')
                    console.receipt(lambda row: row['phase'] == 'CONNECTED', 60, start)
                    start = len(console.text())
                    monitor.call('qom-set', path='/chardevs/bt', property='x-synthetic-keys',
                                 value='00 04 00 00 00 00 00')
                    result['reconnected'] = console.receipt(lambda row: row['reports'] == '1' and
                        row['press'] == '1' and row['held'] == '1' and row['healthy'] == '1', 20, start)
                    start = len(console.text())
                    monitor.call('qom-set', path='/chardevs/bt', property='x-synthetic-keys',
                                 value='00 00 00 00 00 00 00')
                    result['reconnectedRelease'] = console.receipt(lambda row: row['reports'] == '2' and
                        row['release'] == '1' and row['held'] == '0' and row['held_modifier'] == '0', 20, start)
                    start = len(console.text())
                    console.send('d')
                    result['localDisconnect'] = console.receipt(lambda row: row['phase'] == 'READY' and
                        row['healthy'] == '0' and row['held'] == '0' and row['held_modifier'] == '0', 20, start)
            else:
                row = console.receipt(lambda row: row['phase'] in ('READY', 'ERROR') and
                    int(row['error']) != 0 and row['reports'] == '0' and row['healthy'] == '0' and
                    row['held'] == '0' and row['held_modifier'] == '0', 75, start)
                monitor.call('qom-set', error=True, path='/chardevs/bt',
                             property='x-synthetic-keys', value='02 04 00 00 00 00 00')
                result['rejected'] = row
            result['model'] = monitor.call('qom-get', path='/chardevs/bt', property='x-synthetic-status')
            console.drain_queries()
            result['quitAttempted'] = True
            monitor.call('quit')
            result['quitSucceeded'] = True
            need(process.wait(timeout=5) == 0, 'Natural QMP guest exit')
            need(console.eof.wait(3), 'Actual console EOF after natural QMP quit')
            natural = True
            result['passed'] = True
        except Exception as error:
            result['failure'] = str(error)
            if monitor and verified_monitor:
                try:
                    result['model'] = monitor.call('qom-get', path='/chardevs/bt', property='x-synthetic-status')
                except Exception as cleanup:
                    result['modelReadErrorType'] = type(cleanup).__name__
        finally:
            # Each observation is retained even when another cleanup step fails.
            if process and process.poll() is None and monitor and verified_monitor:
                try:
                    if console:
                        console.drain_queries()
                except Exception as cleanup:
                    result['queryDrainErrorType'] = type(cleanup).__name__
                try:
                    result['quitAttempted'] = True
                    monitor.call('quit')
                    result['quitSucceeded'] = True
                except Exception as cleanup:
                    result['quitErrorType'] = type(cleanup).__name__
            if process and process.poll() is None:
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    result['forcedCleanup'] = True
                    try:
                        process.kill()
                        process.wait(timeout=5)
                    except Exception as cleanup:
                        result['processCleanupErrorType'] = type(cleanup).__name__
            result['childExitCode'] = process.returncode if process else None
            result['processNaturalExit'] = bool(process and process.returncode == 0 and
                                                not result['forcedCleanup'])
            if console:
                if result['processNaturalExit']:
                    console.eof.wait(3)
                result['consoleActualEof'] = console.eof.is_set()
                result['consoleReaderError'] = console.failure
                result['consoleQueriesSent'] = console.query_sent
                result['consoleQueriesCompleted'] = console.query_completed
                # Optional metadata must never prevent close or durable reporting.
                try:
                    with console.lock:
                        text = bytes(console.data).decode('utf-8', errors='replace')
                    rows = re.findall(r'BLE-GUEST phase=[^\r\n]+\r?\n', text)
                    if rows:
                        allowed = {'phase', 'error', 'peers', 'reports', 'bad', 'press', 'release',
                                   'modifier', 'healthy', 'held', 'held_modifier', 'query'}
                        values = dict(item.split('=', 1) for item in rows[-1].split()[1:])
                        result['lastGuestReceipt'] = {k: v for k, v in values.items() if k in allowed}
                except Exception as metadata:
                    result['receiptParseErrorType'] = type(metadata).__name__
                try:
                    console.close()
                except Exception as cleanup:
                    result['consoleCloseErrorType'] = type(cleanup).__name__
                finally:
                    result['consoleReaderJoined'] = not console.thread.is_alive()
                    result['consoleLogScope'] = 'whitelisted aggregate receipts only'
                    result['consoleReceivedBytes'] = console.received_bytes
                    result['consolePublicLines'] = console.public_lines
                    result['consoleOmittedLines'] = console.omitted_lines
            if monitor:
                try:
                    monitor.close()
                except Exception as cleanup:
                    result['monitorCloseErrorType'] = type(cleanup).__name__
            natural = result['processNaturalExit'] and result.get('consoleActualEof', False)
            result['naturalExit'] = natural
            result['verifiedMonitor'] = verified_monitor
            result['finalFlashSHA256'] = sha(flash)
            result['passed'] &= natural and result.get('consoleReaderJoined', False)
            (folder/'report.json').write_text(json.dumps(result, indent=2) + '\n')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'flash', 'out'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--case', type=int, choices=range(5), action='append')
    parser.add_argument('--fast-rx', choices=['on', 'off'], default='on',
                        help='Explicit existing UART launch property; default preserves earlier tests')
    parser.add_argument('--policy', choices=['Strict', 'Compatible'], default='Strict',
                        help='Must match the explicit firmware build; no automatic fallback')
    parser.add_argument('--console-transport', choices=['tcp', 'stdio'], default='tcp',
                        help='UART0 test channel only; stdio uses owned anonymous pipes with actual EOF')
    parser.add_argument('--diagnostic-initial', action='store_true',
                        help='One positive initial connect/input/remote-disconnect; reset/negatives are separate')
    args = parser.parse_args()
    selected = args.case or ([0] if args.diagnostic_initial else
                             list(range(4 if args.policy == 'Compatible' else 5)))
    if args.policy == 'Compatible' and 4 in selected:
        parser.error('The inconsistent SC/keysize15 fixture is not a valid Compatible legacy bond')
    if args.diagnostic_initial and selected not in ([[0], [3]] if args.policy == 'Compatible' else [[0]]):
        parser.error('Initial mode accepts case 0, or separately named Compatible auth0/key16 case 3')
    exe, rom, flash, out = args.qemu.resolve(), args.rom_dir.resolve(), args.flash.resolve(), args.out.resolve()
    need(flash.stat().st_size == 0x400000, 'Exact pristine 4-MiB guest flash')
    out.mkdir(parents=True, exist_ok=False)
    helpers = [Path(__file__), Path(__file__).with_name('test_bt_keyboard_chardev.py'),
               Path(__file__).with_name('test_esp32_idf6_compat.py')]
    pins = {str(p): sha(p) for p in [exe, flash, *helpers,
            rom/'esp32-v3-rom.bin', rom/'esp32-v3-rom-app.bin']}
    report = {'passed': False, 'inputs': pins, 'cases': [], 'hostAdmissionOnly': True,
              'diagnosticInitialOnly': args.diagnostic_initial, 'securityPolicy': args.policy,
              'fastRx': args.fast_rx, 'uartCounterfactual': args.fast_rx == 'off',
              'consoleTransport': args.console_transport}
    if args.diagnostic_initial:
        report['deferredStages'] = ['reset/reconnect', 'other policy-specific store cases',
                                    'full pending-open failure qualification', 'first-pair/SMP/cipher/RF/full-game']
    try:
        for fixture in selected:
            result = run_case(exe, rom, flash, out/str(fixture), fixture, args.diagnostic_initial,
                              args.fast_rx, args.policy, args.console_transport)
            report['cases'].append(result)
            need(result['passed'], 'First guest case failed')
        report['passed'] = True
    except Exception as error:
        report['failure'] = str(error)
    finally:
        report['inputsUnchanged'] = all(sha(Path(p)) == expected for p, expected in pins.items())
        report['passed'] &= report['inputsUnchanged']
        (out/'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({'passed': report['passed'], 'failure': report.get('failure')}))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
