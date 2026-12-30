#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run only the reviewed R1 product-bound compatibility family; no compiler."""
import os
import sys

if not (sys.flags.isolated and sys.flags.no_site and sys.flags.no_user_site and
        sys.flags.dont_write_bytecode and sys.flags.optimize == 0):
    raise RuntimeError('Expected ordinary isolated no-site no-bytecode owner')
if os.environ.get('MSYSTEM') or getattr(sys, '_use_alt_sep', True):
    raise RuntimeError('Expected native owner startup')

import ctypes as C
from ctypes import wintypes as W
import hashlib
import json
from pathlib import Path
import re
import shutil
import time

PRODUCTS = (
    'qemu-system-xtensa.exe', 'qemu-system-riscv32.exe',
    'tests/qtest/esp/esp-qtest.exe', 'tests/unit/test-esp32-flash-cache.exe',
    'tests/unit/test-esp32-timing.exe', 'tests/unit/test-esp-rgb.exe',
    'tests/unit/test-esp-gdma.exe',
)
ROMS = ('esp32-v3-rom.bin', 'esp32-v3-rom-app.bin', 'esp32c3-rom.bin',
        'esp32s3_rev0_rom.bin')
LEAVES = (
    '/riscv32.exe/esp/gdma/esp32c3/eof',
    '/riscv32.exe/esp/gdma/esp32c3/bus-error',
    '/riscv32.exe/esp/gdma/esp32c3/reset-start',
    '/riscv32.exe/esp/clock/esp32c3/bt-registers',
    '/riscv32.exe/esp/intmatrix/esp32c3/raw-status',
    '/riscv32.exe/esp/systimer/esp32c3/deadline',
    '/riscv32.exe/esp/systimer/esp32c3/late-target',
    '/riscv32.exe/esp/systimer/esp32c3/period-rearm',
    '/xtensa.exe/esp/gdma/esp32s3/eof',
    '/xtensa.exe/esp/gdma/esp32s3/psram',
    '/xtensa.exe/esp/gdma/esp32s3/reach',
)
FAMILIES = (('clock', 60, 2), ('cpenable', 45, 1), ('cycles', 240, 14),
            ('panels', 240, 16), ('rgb', 60, 2), ('riscv', 45, 2),
            ('s3-mmu', 45, 1))
OVERRIDES = (
    'PYTHONPATH', 'PYTHONHOME', 'PYTHONUSERBASE', 'PYTHONSTARTUP', 'PYTHONINSPECT',
    'GCC_EXEC_PREFIX', 'CPATH', 'C_INCLUDE_PATH', 'CPLUS_INCLUDE_PATH',
    'LIBRARY_PATH', 'COMPILER_PATH', 'COLLECT_GCC_OPTIONS', 'CFLAGS', 'CPPFLAGS',
    'CXXFLAGS', 'LDFLAGS', 'BASH_ENV', 'ENV', 'CC', 'CXX', 'AR', 'AS', 'LD',
    'LD_PRELOAD', 'LD_LIBRARY_PATH', 'CONFIG_SITE', 'MAKEFLAGS', 'NINJAFLAGS',
    'PKG_CONFIG', 'PKG_CONFIG_PATH', 'PKG_CONFIG_LIBDIR',
)
if any(os.environ.get(name) for name in OVERRIDES):
    raise RuntimeError('Nonempty Python/compiler/Bash startup override')


def need(value, message):
    if not value:
        raise RuntimeError(message)


def sha(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


class ProcessEntry(C.Structure):
    _fields_ = [('size', W.DWORD), ('usage', W.DWORD), ('pid', W.DWORD),
                ('heap', C.c_size_t), ('module', W.DWORD), ('threads', W.DWORD),
                ('parent', W.DWORD), ('priority', W.LONG), ('flags', W.DWORD),
                ('name', W.WCHAR * 260)]


def guest_count():
    """Read-only system inventory, including other owners; no process control."""
    kernel = C.WinDLL('kernel32', use_last_error=True)
    kernel.CreateToolhelp32Snapshot.argtypes = [W.DWORD, W.DWORD]
    kernel.CreateToolhelp32Snapshot.restype = W.HANDLE
    for name in ('Process32FirstW', 'Process32NextW'):
        function = getattr(kernel, name)
        function.argtypes = [W.HANDLE, C.POINTER(ProcessEntry)]
        function.restype = W.BOOL
    kernel.CloseHandle.argtypes = [W.HANDLE]
    kernel.CloseHandle.restype = W.BOOL
    snapshot = kernel.CreateToolhelp32Snapshot(2, 0)
    need(snapshot not in (None, W.HANDLE(-1).value), 'System process snapshot failed')
    count = 0
    try:
        entry = ProcessEntry()
        entry.size = C.sizeof(entry)
        need(kernel.Process32FirstW(snapshot, C.byref(entry)), 'First process failed')
        while True:
            name = entry.name.lower()
            count += name.startswith('qemu-system-') and name.endswith('.exe')
            if not kernel.Process32NextW(snapshot, C.byref(entry)):
                need(C.get_last_error() == 18, 'Incomplete system process inventory')
                break
    finally:
        need(kernel.CloseHandle(snapshot), 'System inventory handle did not close')
    return count


class MemoryStatus(C.Structure):
    _fields_ = [('length', W.DWORD), ('load', W.DWORD)] + [
        (name, C.c_uint64) for name in (
            'total', 'available', 'page_total', 'page_available',
            'virtual_total', 'virtual_available', 'extended')]


def resource_gate(support, capsule):
    kernel = support.K
    kernel.GlobalMemoryStatusEx.argtypes = [C.POINTER(MemoryStatus)]
    kernel.GlobalMemoryStatusEx.restype = W.BOOL
    kernel.GetSystemTimes.argtypes = [C.POINTER(C.c_uint64)] * 3
    kernel.GetSystemTimes.restype = W.BOOL
    memory = MemoryStatus()
    memory.length = C.sizeof(memory)
    support.checked(kernel.GlobalMemoryStatusEx(C.byref(memory)))
    first, last = ([C.c_uint64() for _ in range(3)] for _ in range(2))
    support.checked(kernel.GetSystemTimes(*(C.byref(v) for v in first)))
    time.sleep(.5)
    support.checked(kernel.GetSystemTimes(*(C.byref(v) for v in last)))
    total = sum(v.value for v in last[1:]) - sum(v.value for v in first[1:])
    busy = 0 if not total else 100 * (1 - (last[0].value - first[0].value) / total)
    disk = shutil.disk_usage(capsule).free
    need(memory.available >= 12 * 1024**3 and disk >= 8 * 1024**3 and busy < 85,
         'Fresh RAM/disk/CPU resource gate refused')
    return dict(available_ram=memory.available, disk_free=disk, cpu_busy_percent=busy)


def shared_capacity(plan):
    limit = json.loads(Path(plan['guest_config']).read_text())['QEMU_MAX_CONCURRENT']
    need(type(limit) is int and limit > 0 and limit == plan['guest_limit'],
         'Reviewed positive shared guest limit changed')
    count = guest_count()
    need(count < limit, 'Shared guest capacity exhausted')
    return dict(actual=count, limit=limit)


def tap(text, count):
    plans = re.findall(r'^1\.\.(\d+)\r?$', text, re.M)
    rows = re.findall(r'^ok (\d+)(?:[ \t].*)?\r?$', text, re.M)
    need(plans == [str(count)] and [int(n) for n in rows] ==
         list(range(1, count + 1)), 'Exact positive TAP count')
    need(not re.search(r'^not ok|#\s*(SKIP|TODO)', text, re.M | re.I),
         'Rejected TAP skip/failure')


def commands(capsule, plan, output):
    runtime = capsule / 'inputs/runtime'
    rom = capsule / 'inputs/rom'
    result = []
    for name, oracle in (('test-esp32-flash-cache.exe', 'tap9'),
                         ('test-esp32-timing.exe', 'tap16'),
                         ('test-esp-rgb.exe', 'rgb'), ('test-esp-gdma.exe', 'gdma')):
        result.append(dict(label=name, argv=[str(runtime / name)],
                           seconds=30, oracle=oracle, guests=0))
    for leaf in LEAVES:
        target = 'riscv32' if leaf.startswith('/riscv32.exe/') else 'xtensa'
        result.append(dict(label=leaf, argv=[str(runtime / 'esp-qtest.exe'),
                                           '--tap', '-v', '-p', leaf], seconds=30,
                           oracle='tap1', guests=2,
                           qemu=str(runtime / f'qemu-system-{target}.exe')))
    for family, seconds, guests in FAMILIES:
        index = len(result)
        folder = output / f'{index:02d}'
        argv = [plan['python'], '-I', '-S', '-B',
                str(capsule / 'owner/run_esp32_flash_cache_regression_worker.py'),
                '--family', family, '--source', plan['source_root'],
                '--xtensa', str(runtime / 'qemu-system-xtensa.exe'),
                '--riscv', str(runtime / 'qemu-system-riscv32.exe'),
                '--rom', str(rom), '--out', str(folder / 'cases'),
                '--guest-config', plan['guest_config'],
                '--guest-limit', str(plan['guest_limit'])]
        result.append(dict(label=family, argv=argv, seconds=seconds,
                           oracle='worker', guests=guests))
    return result


def main():
    need(len(sys.argv) == 3, 'Expected capsule and reviewed plan SHA-256')
    capsule = Path(sys.argv[1]).resolve(strict=True)
    need(sha(capsule / 'plan.json') == sys.argv[2], 'Reviewed plan changed')
    plan = json.loads((capsule / 'plan.json').read_text(encoding='utf-8-sig'))
    need(plan['schema'] == 'esp32-cache-r1-v1', 'Wrong regression family')
    need(sha(__file__) == plan['owner_sha256'], 'Regression owner changed')
    owner = Path(__file__).resolve().parent
    need(sha(owner / 'run_esp32_flash_cache_native.py') ==
         plan['process_owner_sha256'], 'Qualified process support changed')
    need(Path(sys.executable).resolve() == Path(plan['python']).resolve(),
         'Wrong native interpreter')
    need(all(os.environ.get(key) == value for key, value in
             plan['owner_environment'].items()), 'Native environment changed')
    members = set()
    pins = plan['namespaces'][str(owner)]
    for root, dirs, files in os.walk(owner):
        for name in dirs + files:
            need(not (Path(root) / name).lstat().st_file_attributes & 0x400,
                 'Reparse owner input')
        for name in files:
            path = Path(root) / name
            relative = path.relative_to(owner).as_posix()
            need(relative in pins and sha(path) == pins[relative],
                 'Unreviewed file before helper import')
            members.add(relative)
    need(members == set(pins), 'Owner membership changed before import')
    sys.path.insert(0, str(owner))
    import run_esp32_flash_cache_native as support
    K = support.K
    K.SetErrorMode(0x8003)
    begin = time.monotonic()
    deadline = begin + 1800
    support.check_pins(plan, deadline)
    need(json.loads(Path(plan['b1_independent_path']).read_text())['passed'] is True,
         'Independent B1 collection missing')
    b1 = json.loads(Path(plan['b1_result_path']).read_text())
    need(b1['passed'] and b1['after_pins'] and b1['job_active'] == 0 and
         b1['source'] == plan['source'], 'Wrong B1 producer')
    need(set(b1['products']) == set(PRODUCTS), 'Wrong B1 products')
    for name in PRODUCTS:
        path = capsule / 'inputs/runtime' / Path(name).name
        need(sha(path) == b1['products'][name]['sha256'], 'Product stage changed')
    for path in (capsule, *capsule.parents):
        need(not path.lstat().st_file_attributes & 0x400, 'Reparse output ancestor')
    output = capsule / 'run'
    need(not output.exists(), 'Fresh regression output required')
    resources = resource_gate(support, capsule)
    output.mkdir()
    (output / 'tmp').mkdir()
    cases = commands(capsule, plan, output)
    need(len(cases) == 22 and sum(row['guests'] for row in cases) == 60,
         'Unreviewed graph cardinality')
    need(cases == plan['commands'], 'Declarative command graph changed')
    report = dict(passed=False, source=plan['source'], manifest_sha256=sys.argv[2],
                  before_pins=True, resources=resources, children=[], cases=[])
    job = support.checked(K.CreateJobObjectW(None, None))
    try:
        limits = support.Extended()
        limits.basic.flags = 0x2008
        limits.basic.active_limit = 8
        support.checked(K.SetInformationJobObject(job, 9, C.byref(limits),
                                                 C.sizeof(limits)))
        for index, case in enumerate(cases):
            need(time.monotonic() + case['seconds'] < deadline - 180,
                 'Postcollection reserve exhausted')
            folder = output / f'{index:02d}'
            folder.mkdir()
            environment = dict(plan['environment'])
            capacity = shared_capacity(plan) if case['guests'] else None
            if 'qemu' in case:
                environment['QTEST_QEMU_BINARY'] = case['qemu']
                environment['QTEST_LOG'] = '1'
                for name in ROMS:
                    shutil.copyfile(capsule / 'inputs/rom' / name, folder / name)
            record = support.child(job, case['argv'], folder, environment, index,
                                   deadline - 180, timeout_seconds=case['seconds'],
                                   output_limit=8 * 1024**2)
            report['children'].append(record)
            need(not record.get('error') and record['terminal'] == 0 and
                 record['reader_threads_closed'] and record['active_after'] == 0,
                 'Regression child failed; no retry')
            text = (folder / f'{index}-stdout.log').read_text(encoding='ascii')
            oracle = case['oracle']
            if oracle.startswith('tap'):
                tap(text, int(oracle[3:]))
            elif oracle == 'rgb':
                need(re.search(r'^PASS ESP RGB: 4430 always-on checks, \d+ rejected inputs$',
                               text, re.M), 'RGB checked-operation count')
            elif oracle == 'gdma':
                need('PASS ESP GDMA: 19875 always-on checks; bounded mock I/O' in text,
                     'GDMA checked-operation count')
            else:
                data = json.loads((folder / 'cases/worker-result.json').read_text())
                need(data['passed'] and data['family'] == case['label'] and
                     len(data['actors']) == case['guests'], 'Controller result/count')
            if 'qemu' in case:
                for name in ROMS:
                    need(sha(folder / name) == sha(capsule / 'inputs/rom' / name),
                         'Qtest ROM snapshot changed')
            report['cases'].append(dict(label=case['label'], oracle=oracle,
                                        capacity=capacity, passed=True))
        need(support.accounting(job).total == 82, 'Exact family process cardinality')
        report['passed'] = True
    except BaseException as error:
        report['error'] = type(error).__name__ + ': ' + str(error)
    finally:
        try:
            support.check_pins(plan, deadline)
            report['after_pins'] = True
        except BaseException as error:
            report.update(passed=False, after_pins=False,
                          collection_error=type(error).__name__ + ': ' + str(error))
        report['job_active'] = support.accounting(job).active
        report['job_total'] = support.accounting(job).total
        report['elapsed_seconds'] = time.monotonic() - begin
        report['passed'] &= report['job_active'] == 0 and time.monotonic() < deadline
        support.checked(K.CloseHandle(job))
        with (output / 'result.json').open('x', encoding='utf-8') as stream:
            json.dump(report, stream, indent=2)
    print(json.dumps({key: report[key] for key in ('passed', 'job_active',
                                                  'elapsed_seconds')}), flush=True)
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    sys.exit(main())
