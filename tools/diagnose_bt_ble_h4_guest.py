#!/usr/bin/env python3
"""Bounded assertion-stop observation of the real diagnostic NimBLE UART guest.

Normal ROM/MTD boot; hardware breakpoint and numeric reads only. No inferior
calls, PC/data writes, payload/register dumps or firmware qualification claim.
Raw GDB/MI records remain in bounded memory and are never persisted.
"""
import argparse
import ctypes as ct
from ctypes import wintypes as wt
import json
import os
from pathlib import Path
import queue
import re
import shutil
import socket
import subprocess
import threading
import time
import uuid

from test_bt_ble_firmware_guest import Console, QMP, free_port, need, sha


def owns_listener(port, pid):
    """Inspect only ownership of the requested loopback endpoint; log no table."""
    class Row(ct.Structure):
        _fields_ = [(n, wt.DWORD) for n in ('state', 'local', 'port', 'remote', 'remote_port', 'pid')]
    need(ct.sizeof(Row) == 24, 'Windows TCP row ABI')
    function = ct.WinDLL('iphlpapi').GetExtendedTcpTable
    function.argtypes = [ct.c_void_p, ct.POINTER(wt.DWORD), wt.BOOL, wt.ULONG, ct.c_int, wt.ULONG]
    function.restype = wt.DWORD
    size = wt.DWORD()
    need(function(None, ct.byref(size), False, 2, 3, 0) == 122 and 4 <= size.value <= 1048576,
         'Bounded owner-PID listener table size')
    table = ct.create_string_buffer(size.value)
    need(function(table, ct.byref(size), False, 2, 3, 0) == 0, 'Actual owner-PID listener table')
    count = ct.cast(table, ct.POINTER(wt.DWORD))[0]
    need(4 + count * ct.sizeof(Row) <= size.value, 'TCP table bounds')
    owners = []
    for index in range(count):
        row = Row.from_buffer_copy(table, 4 + index * ct.sizeof(Row))
        if socket.ntohs(row.port & 65535) == port and row.local == 0x0100007f:
            owners.append((row.state, row.pid))
    return owners == [(2, pid)]


class MI:
    def __init__(self, executable):
        env = os.environ.copy()
        env['DEBUGINFOD_URLS'] = ''
        self.process = subprocess.Popen([str(executable), '--nx', '--nh', '--quiet',
            '--interpreter=mi2', '-iex', 'set auto-load off'], stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=env,
            creationflags=subprocess.CREATE_NO_WINDOW)
        self.responses = queue.Queue(maxsize=256)
        self.notice, self.failure, self.sequence, self.received = None, None, 0, 0
        self.stopped, self.eof = threading.Event(), threading.Event()
        self.thread = threading.Thread(target=self.reader, daemon=True)
        self.thread.start()

    def reader(self):
        pending = bytearray()
        try:
            while True:
                data = os.read(self.process.stdout.fileno(), 4096)
                if not data:
                    self.eof.set()
                    need(not pending or pending.strip() == b'(gdb)', 'Complete MI line at actual EOF')
                    return
                self.received += len(data)
                need(self.received <= 131072, 'MI output byte bound')
                pending.extend(data)
                need(len(pending) <= 32768, 'MI line bound')
                while b'\n' in pending:
                    raw, _, pending = pending.partition(b'\n')
                    line = raw.decode('utf-8', errors='replace').strip()
                    if line.startswith('*stopped'):
                        reason = re.search(r'reason="([a-z-]+)"', line)
                        number = re.search(r'bkptno="([0-9.]+)"', line)
                        self.notice = {'reason': reason.group(1) if reason else 'unknown',
                                       'breakpoint': number.group(1) if number else None}
                        self.stopped.set()
                    match = re.match(r'([0-9]+)\^([a-z-]+)', line)
                    if match:
                        self.responses.put_nowait((int(match[1]), match[2], line))
        except Exception as error:
            self.failure = type(error).__name__

    def command(self, text, expected='done'):
        self.sequence += 1
        self.process.stdin.write(f'{self.sequence}{text}\n'.encode('ascii'))
        self.process.stdin.flush()
        try:
            sequence, kind, line = self.responses.get(timeout=5)
        except queue.Empty:
            raise RuntimeError('MI command result deadline') from None
        need(self.failure is None and sequence == self.sequence and kind == expected,
             'Expected bounded MI result class/token')
        return line

    def number(self, expression):
        line = self.command('-data-evaluate-expression ' + json.dumps('(unsigned)(' + expression + ')'))
        value = re.search(r'value="([0-9]+)"', line)
        need(value is not None, 'Only unsigned scalar MI values')
        return int(value.group(1))

    def close(self, result):
        try:
            if self.process.poll() is None:
                self.command('-gdb-exit', 'exit')
            self.process.wait(timeout=5)
        except Exception as error:
            result['gdbCloseErrorType'] = type(error).__name__
            if self.process.poll() is None:
                result['gdbForcedCleanup'] = True
                try:
                    self.process.kill()
                    self.process.wait(timeout=5)
                except Exception as cleanup:
                    result['gdbKillErrorType'] = type(cleanup).__name__
        finally:
            self.thread.join(2)
            result.update(gdbExitCode=self.process.returncode, gdbActualEof=self.eof.is_set(),
                          gdbReaderJoined=not self.thread.is_alive(), gdbReaderError=self.failure,
                          gdbReceivedBytes=self.received)
            self.process.stdin.close()
            self.process.stdout.close()


def observe(args, out):
    flash = out/'flash.bin'
    shutil.copyfile(args.flash, flash)
    ports = [free_port() for _ in range(3)]
    need(len(set(ports)) == 3, 'Distinct owned loopback endpoints')
    monitor_port, console_port, debug_port = ports
    name = 'ble-h4-observe-' + uuid.uuid4().hex
    argv = [str(args.qemu), '-name', name, '-M', 'esp32,audiodev=quiet', '-audiodev', 'none,id=quiet',
        '-L', str(args.rom_dir), '-display', 'none', '-monitor', 'none', '-nic', 'none',
        '-S', '-no-reboot', '-global', 'driver=esp_soc.uart,property=fast-rx,value=on',
        '-drive', f'file={flash.as_posix()},if=mtd,format=raw',
        '-qmp', f'tcp:127.0.0.1:{monitor_port},server=on,wait=off',
        '-serial', f'tcp:127.0.0.1:{console_port},server=on,wait=off', '-serial', 'null',
        '-chardev', 'bt-test,id=bt,profile=ble-keyboard', '-serial', 'chardev:bt',
        '-gdb', f'tcp:127.0.0.1:{debug_port}']
    (out/'argv.json').write_text(json.dumps(argv, indent=2)+'\n')
    result = dict(diagnosticComplete=False, guestPass=False, normalRomMtd=True,
                  expectedObservation='H4 header assertion', forcedCleanup=False,
                  gdbForcedCleanup=False, initialFlashSHA256=sha(flash))
    process = monitor = console = debug = None
    verified = False
    with (out/'qemu.stderr').open('xb') as stderr:
        try:
            result['stage'] = 'launch QEMU'
            process = subprocess.Popen(argv, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                stderr=stderr, creationflags=subprocess.CREATE_NO_WINDOW)
            monitor = QMP(monitor_port)
            need(monitor.call('query-name').get('name') == name, 'Exact diagnostic VM identity')
            verified = True
            result['ownedDebugListener'] = owns_listener(debug_port, process.pid)
            need(result['ownedDebugListener'], 'GDB endpoint belongs to this QEMU child')
            console = Console(console_port, out/'console.log')
            result['stage'] = 'launch and configure MI'
            debug = MI(args.gdb)
            for setting in ['pagination off', 'confirm off', 'print frame-arguments none',
                            'print address off', 'debuginfod enabled off']:
                debug.command('-gdb-set ' + setting)
            debug.command('-file-exec-and-symbols ' + json.dumps(args.elf.as_posix()))
            need(process.poll() is None and owns_listener(debug_port, process.pid),
                 'Live owned GDB endpoint before attach')
            result['stage'] = 'connect MI target'
            debug.command(f'-target-select remote 127.0.0.1:{debug_port}', 'connected')
            result['stage'] = 'set hardware assertion breakpoint'
            line = debug.command('-break-insert -h __assert_func')
            number = re.search(r'number="([0-9.]+)"', line)
            need(number is not None and 'type="hw breakpoint"' in line, 'Actual hardware assert breakpoint')
            debug.stopped.clear()
            debug.command('-exec-continue', 'running')
            result['stage'] = 'normal ROM ready and scan'
            console.wait(lambda text: 'synthetic-store-only start=0 policy=Strict' in text, 30)
            console.receipt(lambda row: row['phase'] == 'READY', 30)
            console.send('0')
            console.wait(lambda text: 'fixture=0 result=0' in text, 10)
            console.send('s')
            console.receipt(lambda row: row['phase'] == 'SELECT' and row['peers'] == '1', 35)
            console.send('c')
            console.wait(lambda text: 'BLE-GUEST connect=1' in text, 10)
            result['stage'] = 'wait for expected assertion'
            need(debug.stopped.wait(60), 'Bounded assertion breakpoint observation')
            need(debug.notice == {'reason': 'breakpoint-hit', 'breakpoint': number.group(1)},
                 'Expected hardware assertion stop')
            result['stage'] = 'verify symbolic assertion identity'
            frames = debug.command('-stack-list-frames 0 3')
            result['expectedH4AssertionIdentity'] = any(
                'func="hci_h4_sm_rx"' in frame and 'hci_h4.c' in frame and 'line="292"' in frame
                for frame in re.findall(r'frame=\{([^{}]+)\}', frames))
            need(result['expectedH4AssertionIdentity'], 'Exact symbolic H4 assertion caller/line')
            expressions = {name: 'hci_uart_h4sm.' + name for name in ['state', 'pkt_type', 'min_len', 'len', 'exp_len']}
            expressions['frameBufferAllocated'] = 'hci_uart_h4sm.buf != 0'
            for label, member in [('commands', '_pool_cmd'), ('events', '_pool_evt'),
                                  ('discard', '_pool_evt_lo'), ('acl', '_pool_acl.mpe_mp')]:
                for field in ['mp_num_free', 'mp_num_blocks', 'mp_min_free']:
                    expressions[label + '_' + field] = 'ble_trans_ctx->' + member + '.' + field
            result['metadata'] = {}
            for label, expression in expressions.items():
                result['stage'] = 'read scalar ' + label
                result['metadata'][label] = debug.number(expression)
            packet_type = result['metadata']['pkt_type']
            if packet_type == 4:
                result['declaredPayloadLength'] = debug.number('hci_uart_h4sm.hdr[1]')
                result['knownEventClasses'] = {label: debug.number('hci_uart_h4sm.hdr[0] == ' + str(code))
                    for label, code in [('version', 12), ('complete', 14), ('status', 15),
                                        ('completedPackets', 19), ('leMeta', 62), ('encryption', 8),
                                        ('disconnect', 5), ('hardwareError', 16)]}
            elif packet_type == 1:
                result['declaredPayloadLength'] = debug.number('hci_uart_h4sm.hdr[2]')
            elif packet_type in (2, 5):
                result['declaredPayloadLength'] = debug.number(
                    '(hci_uart_h4sm.hdr[2] | ((unsigned)hci_uart_h4sm.hdr[3] << 8))' +
                    (' & 16383' if packet_type == 5 else ''))
            need(result['metadata']['state'] == 1, 'Observed H4 wait-for-header state')
            result['model'] = monitor.call('qom-get', path='/chardevs/bt', property='x-synthetic-status')
            result['diagnosticComplete'] = True
            result['stage'] = 'observation complete'
        except Exception as error:
            result['failureType'] = type(error).__name__
        finally:
            if monitor and verified and process and process.poll() is None:
                try:
                    monitor.call('quit')
                    result['quitSucceeded'] = True
                except Exception as error:
                    result['quitErrorType'] = type(error).__name__
            if process:
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    result['forcedCleanup'] = True
                    try:
                        process.kill()
                        process.wait(timeout=5)
                    except Exception as error:
                        result['childKillErrorType'] = type(error).__name__
                result['childExitCode'] = process.returncode
            if debug:
                try:
                    debug.close(result)
                except Exception as error:
                    result['gdbCleanupErrorType'] = type(error).__name__
            if console:
                console.eof.wait(3)
                result['consoleActualEof'] = console.eof.is_set()
                result['consoleReaderError'] = console.failure
                try:
                    console.close()
                except Exception as error:
                    result['consoleCloseErrorType'] = type(error).__name__
                result['consoleReaderJoined'] = not console.thread.is_alive()
            if monitor:
                try:
                    monitor.close()
                except Exception as error:
                    result['monitorCloseErrorType'] = type(error).__name__
            result['verifiedMonitor'] = verified
            result['finalFlashSHA256'] = sha(flash)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ['qemu', 'rom-dir', 'flash', 'elf', 'gdb', 'out']:
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    for name in ['qemu', 'rom_dir', 'flash', 'elf', 'gdb', 'out']:
        setattr(args, name, getattr(args, name).resolve())
    args.out.mkdir(parents=True, exist_ok=False)
    need(args.flash.stat().st_size == 0x400000, 'Pinned pristine four-MiB flash')
    paths = [args.qemu, args.flash, args.elf, args.gdb, Path(__file__),
             Path(__file__).with_name('test_bt_ble_firmware_guest.py'),
             Path(__file__).with_name('test_bt_keyboard_chardev.py'),
             Path(__file__).with_name('test_esp32_idf6_compat.py'),
             args.rom_dir/'esp32-v3-rom.bin', args.rom_dir/'esp32-v3-rom-app.bin']
    inputs = {str(path): sha(path) for path in paths}
    report = observe(args, args.out)
    report['inputs'] = inputs
    report['inputsUnchanged'] = all(sha(Path(path)) == value for path, value in inputs.items())
    report['passed'] = bool(report['diagnosticComplete'] and report.get('childExitCode') == 0 and
        not report['forcedCleanup'] and not report['gdbForcedCleanup'] and report.get('gdbExitCode') == 0 and
        report.get('gdbActualEof') and report.get('gdbReaderJoined') and report.get('consoleActualEof') and
        report.get('consoleReaderJoined') and report['inputsUnchanged'] and not report.get('gdbReaderError'))
    (args.out/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps({'diagnosticComplete': report['diagnosticComplete'], 'passed': report['passed'],
                      'guestPass': False, 'failureType': report.get('failureType')}))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
