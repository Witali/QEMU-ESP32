#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare matched built-in and DLL PCF hosts inside the qualified Job owner.

This measures a QTest-driven controller/device/GPIO path, not isolated callback
cycles. The execution capsule must bind the matched builds and their inputs.
"""
import argparse
from contextlib import closing
import ctypes as C
from ctypes import wintypes as W
import hashlib
import json
from pathlib import Path
from statistics import median
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_esp32_cyd_panel import Panel
from test_esp32_idf6_compat import need
from test_esp32_keyboard_uart import QMP
from test_esp32_pcf8574 import Master, UART_STATUS
from test_esp_modules import port


class ProcessCPU:
    """Sample only the selected QEMU process, outside each timed batch."""

    def __init__(self, pid):
        self.kernel = C.WinDLL('kernel32', use_last_error=True)
        self.kernel.OpenProcess.argtypes = [W.DWORD, W.BOOL, W.DWORD]
        self.kernel.OpenProcess.restype = W.HANDLE
        self.kernel.GetProcessTimes.argtypes = [W.HANDLE] + [C.POINTER(W.FILETIME)] * 4
        self.kernel.GetProcessTimes.restype = W.BOOL
        self.kernel.CloseHandle.argtypes = [W.HANDLE]
        self.kernel.CloseHandle.restype = W.BOOL
        self.handle = self.kernel.OpenProcess(0x1000, False, pid)
        need(self.handle, 'Cannot open the owned QEMU process for CPU accounting')

    def times(self):
        creation, exit_time, kernel, user = (W.FILETIME() for _ in range(4))
        need(self.kernel.GetProcessTimes(self.handle, C.byref(creation),
                                        C.byref(exit_time), C.byref(kernel), C.byref(user)),
             'QEMU CPU time collection failed')
        return {name: ((value.dwHighDateTime << 32) | value.dwLowDateTime) * 100
                for name, value in (('kernel_ns', kernel), ('user_ns', user))}

    def close(self):
        if self.handle:
            handle, self.handle = self.handle, None
            need(self.kernel.CloseHandle(handle), 'CPU accounting handle did not close')


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def set_inputs(vm, width, value):
    for pin in range(width):
        vm.command(f'set_irq_in /machine/peripheral/bench unnamed-gpio-in {pin} '
                   f'{(value >> pin) & 1}')


def output_data(width, index):
    value = (index * 73) & 255
    if width == 8:
        return bytes(value ^ (255 if i & 1 else 0) for i in range(30))
    return bytes(byte for i in range(15)
                 for byte in (((value + i * 17) & 255), ((value + i * 17) & 255) ^ 255))


def measure(cpu, bus, iterations, action):
    before = cpu.times()
    phases = bus.phases
    start = time.perf_counter_ns()
    action()
    wall = time.perf_counter_ns() - start
    after = cpu.times()
    result = {name: after[name] - before[name] for name in before}
    need(wall > 0 and all(value >= 0 for value in result.values()), 'Invalid timing sample')
    result.update(wall_ns=wall, total_cpu_ns=result['user_ns'] + result['kernel_ns'],
                  i2c_phases=bus.phases - phases, payload_bytes=iterations * 30)
    result['payload_bytes_per_wall_second'] = iterations * 30 * 1_000_000_000 / wall
    return result


def sample(host, library, rom, folder, model, iterations):
    folder.mkdir()
    width = 8 if model == 'pcf8574' else 16
    qmp_port = port()
    command = [str(host), '-L', str(rom), '-display', 'none', '-serial', 'none',
               '-monitor', 'none', '-nic', 'none', '-S', '-M', 'esp32,modular=on',
               '-accel', 'qtest', '-qtest', 'stdio', '-qtest-log', 'none',
               '-qmp', f'tcp:127.0.0.1:{qmp_port},server=on,wait=off']
    if library:
        command += ['-device-module', 'file=' + str(library).replace(',', ',,')]
    command += ['-device', f'{model},id=bench,bus=/i2c0/i2c,address=0x20']
    # Prepare identical payloads before starting either process or timed batch.
    outputs = [output_data(width, i) for i in range(iterations)]
    masks = [((i * 0x9e37) ^ (i >> 1)) & ((1 << width) - 1) for i in range(iterations)]
    start = time.perf_counter_ns()
    with closing(Panel(command, folder)) as vm:
        vm.read(UART_STATUS)
        result = {'startup_ready_wall_ns': time.perf_counter_ns() - start}
        with closing(QMP(qmp_port)) as qmp, closing(ProcessCPU(vm.proc.pid)) as cpu:
            bus = Master(vm, 0x20)
            set_inputs(vm, width, (1 << width) - 1)

            def write_batch():
                for data in outputs:
                    bus.write(*data)

            def input_batch():
                for mask in masks:
                    set_inputs(vm, width, mask)
                    expected = mask.to_bytes(width // 8, 'little')
                    bus.expect_bytes(expected * (30 // len(expected)))

            # A fixed warmup is excluded from both throughput measurements.
            for data in outputs[:8]:
                bus.write(*data)
            result['output'] = measure(cpu, bus, iterations, write_batch)
            need(result['output']['i2c_phases'] == iterations * 2, 'Output operation count')
            bus.expect_bytes(outputs[-1][-(width // 8):])

            bus.write(*([255] * (width // 8)))
            for mask in masks[:8]:
                set_inputs(vm, width, mask)
                bus.expect_bytes(mask.to_bytes(width // 8, 'little'))
            result['input'] = measure(cpu, bus, iterations, input_batch)
            need(result['input']['i2c_phases'] == iterations * 3, 'Input operation count')
            qmp.execute('quit')
            need(vm.proc.wait(timeout=3) == 0, 'Benchmark QEMU did not quit naturally')
            need(vm.eof.wait(3), 'Benchmark QTest stdout EOF missing')
            vm.close(expected_exit=True)
        need(not vm.errors, 'Benchmark process or reader closure failed')
    result['natural_quit_and_reader_eof'] = True
    return result


def compare(rows, pairs, model, workload, metric):
    paired = []
    for pair in range(pairs):
        values = {}
        for arm in ('builtin', 'dll'):
            matches = [row for row in rows if not row['cache_warmup'] and
                       (row['pair'], row['model'], row['arm']) == (pair, model, arm)]
            need(len(matches) == 1, 'Missing or repeated benchmark sample')
            row = matches[0]
            values[arm] = row[workload][metric] if workload else row[metric]
        baseline = values['builtin']
        paired.append(dict(values, difference=values['dll'] - baseline,
                           dll_over_builtin_percent=(100 * (values['dll'] / baseline - 1)
                                                     if baseline > 0 else None)))
    percentages = [row['dll_over_builtin_percent'] for row in paired]
    return {'paired_samples': paired,
            'median_builtin': median(row['builtin'] for row in paired),
            'median_dll': median(row['dll'] for row in paired),
            'median_difference': median(row['difference'] for row in paired),
            'median_paired_percent': (median(percentages)
                                      if all(value is not None for value in percentages) else None),
            'difference_range': [min(row['difference'] for row in paired),
                                 max(row['difference'] for row in paired)]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('builtin', 'dll-host', 'library', 'rom-dir', 'out'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--pairs', type=int, choices=(2, 4, 6), default=4)
    parser.add_argument('--iterations', type=int, choices=(32, 64, 128, 256), default=64)
    args = parser.parse_args()
    need(sys.platform == 'win32', 'This benchmark uses Windows per-process CPU accounting')
    hosts = {'builtin': args.builtin.resolve(), 'dll': args.dll_host.resolve()}
    library, rom, out = args.library.resolve(), args.rom_dir.resolve(), args.out.resolve()
    inputs = {str(path): digest(path) for path in (*hosts.values(), library)}
    need(inputs[str(hosts['builtin'])] != inputs[str(hosts['dll'])],
         'Built-in and DLL placement require distinct matched hosts')
    out.mkdir(parents=True, exist_ok=False)
    report = {'passed': False, 'inputs': inputs, 'pairs': args.pairs,
              'iterations': args.iterations, 'cpu_accounting_unit_ns': 100,
              'scope': 'QTest-driven ESP32 controller/I2C/PCF/GPIO path; no guest CPU',
              'limits': ['Includes QTest transport, MMIO, checks and trace output',
                         'Output GPIOs have no downstream frontend consumers',
                         'Startup includes process and machine initialization',
                         'No isolated callback cost or result for other device providers'],
              'samples': [], 'comparisons': {}}
    try:
        for model in ('pcf8574', 'pcf8575'):
            # One discarded pair primes process/file caches; do not claim cold startup.
            for pair in range(-1, args.pairs):
                order = ('builtin', 'dll') if pair % 2 == 0 else ('dll', 'builtin')
                for arm in order:
                    folder = out / f'{model}-{pair + 1}-{arm}'
                    row = {'model': model, 'pair': pair, 'arm': arm,
                           'cache_warmup': pair == -1}
                    row.update(sample(hosts[arm], library if arm == 'dll' else None,
                                      rom, folder, model, args.iterations))
                    report['samples'].append(row)
        for model in ('pcf8574', 'pcf8575'):
            comparisons = {'startup_ready_wall_ns': compare(report['samples'], args.pairs,
                                                           model, None, 'startup_ready_wall_ns')}
            for workload in ('output', 'input'):
                comparisons[workload] = {
                    metric: compare(report['samples'], args.pairs, model, workload, metric)
                    for metric in ('wall_ns', 'user_ns', 'kernel_ns', 'total_cpu_ns')}
            report['comparisons'][model] = comparisons
        report['passed'] = True
    finally:
        report['inputs_unchanged'] = all(digest(Path(path)) == value for path, value in inputs.items())
        report['passed'] &= report['inputs_unchanged']
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    need(report['passed'], 'Matched PCF runtime benchmark failed')
    print(json.dumps({'passed': True, 'pairs_per_model': args.pairs,
                      'iterations_per_workload': args.iterations}))


if __name__ == '__main__':
    main()
