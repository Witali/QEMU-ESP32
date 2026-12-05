#!/usr/bin/env python3
"""Measure fixed Xtensa work with host clocks, without SD/LCD/audio activity."""
import argparse
import ctypes
from ctypes import wintypes
import hashlib
import json
import os
from pathlib import Path
import re
import select
import socket
import statistics
import subprocess
import sys
import time

sys.dont_write_bytecode = True
from test_esp32_i2s_dac import QMP

if not __debug__:
    raise RuntimeError('Run without Python -O')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def lcg_result(iterations, value=0x12345678):
    mask = 0xffffffff
    mul, inc, am, ai = 1664525, 1013904223, 1, 0
    steps = iterations * 3
    while steps:
        if steps & 1:
            am, ai = am * mul & mask, (ai * mul + inc) & mask
        inc, mul = inc * (mul + 1) & mask, mul * mul & mask
        steps >>= 1
    return (am * value + ai) & mask


class HostCounters:
    def __init__(self, process, cpus):
        self.process = process
        self.api = ctypes.WinDLL('kernel32', use_last_error=True)
        signature = [wintypes.HANDLE] + [ctypes.POINTER(wintypes.FILETIME)] * 4
        self.api.GetProcessTimes.argtypes = signature
        self.api.GetThreadTimes.argtypes = signature
        self.api.GetSystemTimes.argtypes = [ctypes.POINTER(wintypes.FILETIME)] * 3
        self.api.OpenThread.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
        self.api.OpenThread.restype = wintypes.HANDLE
        self.api.CloseHandle.argtypes = [wintypes.HANDLE]
        self.threads = [self.api.OpenThread(0x0040, False, tid)
                        for tid in sorted({row['thread-id'] for row in cpus})]
        if not all(self.threads):
            raise ctypes.WinError(ctypes.get_last_error())

    @staticmethod
    def seconds(value):
        return ((value.dwHighDateTime << 32) | value.dwLowDateTime) * 1e-7

    def cpu_time(self, handle, thread=False):
        times = [wintypes.FILETIME() for _ in range(4)]
        function = self.api.GetThreadTimes if thread else self.api.GetProcessTimes
        if not function(handle, *[ctypes.byref(v) for v in times]):
            raise ctypes.WinError(ctypes.get_last_error())
        return self.seconds(times[2]) + self.seconds(times[3])

    def read(self):
        system = [wintypes.FILETIME() for _ in range(3)]
        if not self.api.GetSystemTimes(*[ctypes.byref(v) for v in system]):
            raise ctypes.WinError(ctypes.get_last_error())
        return {'process_cpu_s': self.cpu_time(int(self.process._handle)),
                'vcpu_cpu_s': sum(self.cpu_time(h, True) for h in self.threads),
                'system_idle_s': self.seconds(system[0]),
                'system_total_s': self.seconds(system[1]) + self.seconds(system[2])}

    def close(self):
        for handle in self.threads:
            self.api.CloseHandle(handle)


def free_port():
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        return listener.getsockname()[1]


def fit_clock(rows):
    xs = [(r['receive_ns'] - rows[0]['receive_ns']) / 1e9 for r in rows]
    ys = [(r['us1'] - rows[0]['us1']) / 1e6 for r in rows]
    mx, my = statistics.mean(xs), statistics.mean(ys)
    slope = sum((x-mx)*(y-my) for x, y in zip(xs, ys)) / sum((x-mx)**2 for x in xs)
    return {'guest_seconds_per_host_second': slope,
            'max_receipt_fit_residual_ms': max(abs(y-my-slope*(x-mx)) for x, y in zip(xs, ys))*1000}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('qemu', 'rom-dir', 'guest-build', 'out'):
        parser.add_argument('--'+name, type=Path, required=True)
    parser.add_argument('--dll-dir', type=Path)
    parser.add_argument('--protect-binary', type=Path, action='append', default=[])
    args = parser.parse_args()
    assert os.name == 'nt', 'Host CPU accounting in this probe requires Windows'
    out, build, qemu = args.out.resolve(), args.guest_build.resolve(), args.qemu.resolve()
    out.mkdir(parents=True, exist_ok=False)
    image = bytearray(b'\xff' * (4 * 1024 * 1024))
    inputs = [qemu, build/'sdkconfig', build/'fixed_work_probe.elf', Path(__file__).resolve()]
    for offset, relative in json.loads((build/'flasher_args.json').read_text())['flash_files'].items():
        path = build/relative
        raw = path.read_bytes()
        start = int(offset, 0)
        assert start + len(raw) <= len(image)
        image[start:start+len(raw)] = raw
        inputs.append(path)
    flash = out/'synthetic-flash.bin'
    flash.write_bytes(image)
    inputs += [flash] + [p.resolve() for p in args.protect_binary]
    before = {str(p): sha(p) for p in inputs}
    qmp_port, uart_port = free_port(), free_port()
    command = [str(qemu), '-M', 'esp32,modular=on,audiodev=quiet',
        '-accel', 'tcg,thread=single', '-smp', '2', '-L', str(args.rom_dir.resolve()),
        '-drive', f'file={flash},if=mtd,format=raw,snapshot=on',
        '-nic', 'none', '-display', 'none', '-monitor', 'none',
        '-audiodev', 'none,id=quiet', '-chardev',
        f'socket,id=uart,host=127.0.0.1,port={uart_port},server=on,wait=off,nodelay=on',
        '-serial', 'chardev:uart', '-qmp', f'tcp:127.0.0.1:{qmp_port},server=on,wait=off', '-S']
    env = os.environ.copy()
    if args.dll_dir:
        env['PATH'] = str(args.dll_dir.resolve()) + os.pathsep + env['PATH']
    report = {'passed': False, 'command': command, 'inputs_sha256': before,
              'scope': 'Fixed register-only IRAM work; no SD, LCD, DAC, network or physical board',
              'icount': False, 'virtual_cpus': 2, 'host_logical_cpus': os.cpu_count(), 'samples': []}
    qmp = uart = host = None
    with (out/'qemu.log').open('wb') as errors:
        process = subprocess.Popen(command, stdout=errors, stderr=errors, env=env,
                                   creationflags=subprocess.CREATE_NO_WINDOW)
    try:
        deadline = time.monotonic() + 15
        while qmp is None or uart is None:
            assert process.poll() is None, 'QEMU exited during observer connection'
            assert time.monotonic() < deadline, 'Observer connection timeout'
            try:
                if qmp is None:
                    qmp = QMP(qmp_port)
                if uart is None:
                    uart = socket.create_connection(('127.0.0.1', uart_port), timeout=.2)
            except OSError:
                time.sleep(.03)
        uart.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        uart.setblocking(False)
        host = HostCounters(process, qmp.execute('query-cpus-fast'))
        report['vcpu_host_threads'] = len(host.threads)
        assert len(host.threads) == 1, 'Expected shared round-robin TCG thread'
        qmp.execute('cont')
        deadline = time.monotonic() + 180
        pending, buffer, done = None, b'', False
        with (out/'uart.log').open('wb') as rawlog:
            while time.monotonic() < deadline and not done:
                assert process.poll() is None, 'QEMU exited before BENCH_DONE'
                if not select.select([uart], [], [], .001)[0]:
                    continue
                chunk = uart.recv(65536)
                assert chunk, 'Unexpected UART EOF'
                receipt = time.perf_counter_ns()
                rawlog.write(chunk)
                buffer += chunk
                while b'\n' in buffer:
                    raw, buffer = buffer.split(b'\n', 1)
                    text = raw.decode(errors='replace').strip()
                    assert not re.search(r'Guru Meditation|abort\(\)|assert failed', text), 'Guest failed; inspect UART'
                    config = re.search(r'BENCH_CONFIG cpu_hz=(\d+) apb_hz=(\d+) cpu=(\d+) kernel=(0x[0-9a-f]+)', text)
                    if config:
                        report['cpu_hz'], report['apb_hz'], report['guest_cpu'] = map(int, config.groups()[:3])
                        report['kernel_address'] = config[4]
                    ready = re.search(r'BENCH_READY index=(\d+) iterations=(\d+)', text)
                    if ready:
                        assert pending is None, 'Overlapping samples'
                        pending = {'index': int(ready[1]), 'iterations': int(ready[2]),
                                   'cpu_before': host.read(), 'send_ns': time.perf_counter_ns()}
                        uart.sendall(b'G\n')
                    match = re.search(r'BENCH_RESULT index=(\d+) iterations=(\d+) us0=(\d+) us1=(\d+) cc0=(\d+) cc1=(\d+) checksum=(\d+)', text)
                    if match:
                        row = dict(zip(('index','iterations','us0','us1','cc0','cc1','checksum'), map(int, match.groups())))
                        assert pending and row['index'] == pending['index'] and row['iterations'] == pending['iterations']
                        assert row['checksum'] == lcg_result(row['iterations']), 'LCG oracle mismatch'
                        row.update(pending)
                        row['receive_ns'], row['cpu_after'] = receipt, host.read()
                        row['host_handshake_s'] = (receipt-row['send_ns'])/1e9
                        row['guest_kernel_s'] = (row['us1']-row['us0'])/1e6
                        row['ccount_delta_mod32'] = (row['cc1']-row['cc0']) & 0xffffffff
                        row['kernel_guest_instructions'] = row['iterations']*8
                        if row['iterations']:
                            row['iterations_per_host_s'] = row['iterations']/row['host_handshake_s']
                            row['kernel_mips_observed'] = row['kernel_guest_instructions']/row['host_handshake_s']/1e6
                            row['guest_to_host_ratio'] = row['guest_kernel_s']/row['host_handshake_s']
                        report['samples'].append(row)
                        print(json.dumps({k: row[k] for k in ('index','iterations','host_handshake_s','guest_kernel_s','checksum')}), flush=True)
                        pending = None
                    if 'BENCH_DONE samples=15' in text:
                        done = True
        assert done and len(report['samples']) == 15, 'Incomplete benchmark'
        qmp.execute('quit')
        process.wait(timeout=5)
        rows = report['samples']
        report['clock_fit'] = fit_clock(rows)
        report['noop_roundtrip_median_ms'] = statistics.median(r['host_handshake_s'] for r in rows if not r['iterations'])*1000
        report['groups'] = []
        for n in sorted({r['iterations'] for r in rows if r['iterations']}):
            selected = [r for r in rows if r['iterations'] == n]
            cpu = lambda key: sum(r['cpu_after'][key]-r['cpu_before'][key] for r in selected)
            wall = sum(r['host_handshake_s'] for r in selected)
            total = cpu('system_total_s')
            report['groups'].append({'iterations': n, 'repeats': len(selected),
                'host_s_median': statistics.median(r['host_handshake_s'] for r in selected),
                'host_s_min': min(r['host_handshake_s'] for r in selected),
                'host_s_max': max(r['host_handshake_s'] for r in selected),
                'guest_s_median': statistics.median(r['guest_kernel_s'] for r in selected),
                'kernel_mips_median': statistics.median(r['kernel_mips_observed'] for r in selected),
                'guest_to_host_ratio_median': statistics.median(r['guest_to_host_ratio'] for r in selected),
                'process_core_equivalents': cpu('process_cpu_s')/wall,
                'vcpu_core_equivalents': cpu('vcpu_cpu_s')/wall,
                'host_busy_fraction': 1-cpu('system_idle_s')/total if total else None})
        report['inputs_unchanged'] = all(sha(Path(p)) == value for p, value in before.items())
        report['passed'] = report['inputs_unchanged']
    except Exception as error:
        report['error'] = str(error)
        raise
    finally:
        if process.poll() is None:
            process.terminate()
            process.wait(timeout=5)
        if uart:
            uart.close()
        if qmp:
            qmp.close()
        if host:
            host.close()
        (out/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps({key: report[key] for key in ('passed','clock_fit','noop_roundtrip_median_ms','groups')}, indent=2))


if __name__ == '__main__':
    main()
