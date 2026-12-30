#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""One reviewed offline configure/-j2 Ninja family; no tests or installation.

Reuses the independently collected N1 suspended-process/Job/pipe owner. Its
original default bounds remain unchanged. Invoke only after exact B1 review.
"""
import os
import sys

# These guards run before loading the process owner or other project helpers.
if not (sys.flags.isolated and sys.flags.no_site and sys.flags.no_user_site and
        sys.flags.dont_write_bytecode and sys.flags.optimize == 0):
    raise RuntimeError('Expected ordinary isolated no-site no-bytecode owner')
if os.environ.get('MSYSTEM') or getattr(sys, '_use_alt_sep', True):
    raise RuntimeError('Native owner requires MSYSTEM absent and native paths')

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

import ctypes as C
from ctypes import wintypes as W
import hashlib
import json
from pathlib import Path
import shutil
import time


def need(value, message):
    if not value:
        raise RuntimeError(message)


def sha(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()

PRODUCTS = (
    'qemu-system-xtensa.exe', 'qemu-system-riscv32.exe',
    'tests/qtest/esp/esp-qtest.exe', 'tests/unit/test-esp32-flash-cache.exe',
    'tests/unit/test-esp32-timing.exe', 'tests/unit/test-esp-rgb.exe',
    'tests/unit/test-esp-gdma.exe',
)


class MemoryStatus(C.Structure):
    _fields_ = [('length', W.DWORD), ('load', W.DWORD)] + [
        (name, C.c_uint64) for name in (
            'total', 'available', 'page_total', 'page_available',
            'virtual_total', 'virtual_available', 'extended')]


def cpu_times():
    values = [C.c_uint64() for _ in range(3)]
    checked(K.GetSystemTimes(*(C.byref(value) for value in values)))
    return [value.value for value in values]


def main():
    global K, checked
    need(len(sys.argv) == 3, 'Expected capsule and reviewed plan SHA-256')
    capsule = Path(sys.argv[1]).resolve(strict=True)
    need(sha(capsule / 'plan.json') == sys.argv[2], 'Reviewed plan changed')
    plan = json.loads((capsule / 'plan.json').read_text(encoding='utf-8-sig'))
    need(plan['schema'] == 'esp32-cache-b1-v1', 'Wrong build family')
    need(plan['products'] == list(PRODUCTS), 'Unreviewed product selection')
    need(sha(__file__) == plan['owner_sha256'], 'Build owner changed')
    need(sha(Path(__file__).with_name('run_esp32_flash_cache_native.py')) ==
         plan['process_owner_sha256'], 'Shared process owner changed')
    need(Path(sys.executable).resolve() == Path(plan['python']).resolve(),
         'Wrong interpreter')
    need(all(os.environ.get(key) == value for key, value in
             plan['owner_environment'].items()), 'Native owner environment changed')
    owner = Path(__file__).resolve().parent
    owner_pins = plan['namespaces'][str(owner)]
    members = set()
    for root, dirs, files in os.walk(owner):
        for name in dirs + files:
            path = Path(root) / name
            need(not path.lstat().st_file_attributes & 0x400, 'Reparse owner input')
        for name in files:
            path = Path(root) / name
            relative = path.relative_to(owner).as_posix()
            need(relative in owner_pins and sha(path) == owner_pins[relative],
                 'Unreviewed owner file before helper import')
            members.add(relative)
    need(members == set(owner_pins), 'Owner namespace changed before helper import')
    sys.path.insert(0, str(owner))
    from run_esp32_flash_cache_native import (
        Extended, K, accounting, check_pins, checked, child,
    )
    K.GlobalMemoryStatusEx.argtypes = [C.POINTER(MemoryStatus)]
    K.GlobalMemoryStatusEx.restype = W.BOOL
    K.GetSystemTimes.argtypes = [C.POINTER(C.c_uint64)] * 3
    K.GetSystemTimes.restype = W.BOOL
    expected = [plan['bash'], '--noprofile', '--norc', plan['worker_posix']]
    need(plan['command'] == expected, 'Exact worker argv mismatch')
    need(plan['compiler_jobs'] == 2 and plan['graph_seconds'] == 3600 and
         plan['family_seconds'] == 4200, 'Unreviewed resource bounds')
    K.SetErrorMode(0x8003)
    begin = time.monotonic()
    deadline = begin + plan['family_seconds']
    check_pins(plan, deadline)
    for path in (capsule, *capsule.parents):
        need(not path.lstat().st_file_attributes & 0x400, 'Reparse output ancestor')
    need(not (capsule / 'build').exists() and not (capsule / 'run').exists(),
         'Build output already exists')
    memory = MemoryStatus()
    memory.length = C.sizeof(memory)
    checked(K.GlobalMemoryStatusEx(C.byref(memory)))
    first = cpu_times()
    time.sleep(.5)
    last = cpu_times()
    total = last[1] + last[2] - first[1] - first[2]
    cpu_busy = 0 if not total else 100 * (1 - (last[0] - first[0]) / total)
    disk = shutil.disk_usage(capsule)
    need(memory.available >= 4 * 1024**3, 'Less than 4 GiB available physical RAM')
    need(disk.free >= 6 * 1024**3, 'Less than 6 GiB free on capsule volume')
    need(cpu_busy < 85, 'Host CPU already at or above 85 percent')
    output = capsule / 'run'
    output.mkdir()
    (output / 'tmp').mkdir()
    (capsule / 'build').mkdir()
    report = dict(source=plan['source'], manifest_sha256=sys.argv[2],
                  passed=False, before_pins=True, children=[],
                  resources=dict(available_ram=memory.available, disk_free=disk.free,
                                 cpu_busy_percent=cpu_busy, cpu_count=os.cpu_count()))
    job = checked(K.CreateJobObjectW(None, None))
    try:
        limits = Extended()
        limits.basic.flags = 0x2008
        limits.basic.active_limit = 16
        checked(K.SetInformationJobObject(job, 9, C.byref(limits), C.sizeof(limits)))
        record = child(job, plan['command'], output, plan['environment'], 0,
                       deadline, timeout_seconds=plan['graph_seconds'],
                       output_limit=8 * 1024**2)
        report['children'].append(record)
        need(not record.get('error') and record['terminal'] == 0 and
             record['reader_threads_closed'] and record['active_after'] == 0,
             'Build family failed; no retry')
        products = {}
        for name in PRODUCTS:
            path = capsule / 'build' / name
            need(path.is_file() and path.stat().st_size > 0, 'Missing build product')
            need(not path.lstat().st_file_attributes & 0x400, 'Reparse build product')
            products[name] = dict(sha256=sha(path), bytes=path.stat().st_size)
        report['products'] = products
        report['passed'] = True
    except BaseException as error:
        report['error'] = type(error).__name__ + ': ' + str(error)
    finally:
        try:
            check_pins(plan, deadline)
            report['after_pins'] = True
        except BaseException as error:
            report['passed'] = False
            report['after_pins'] = False
            report['collection_error'] = type(error).__name__ + ': ' + str(error)
        report['job_active'] = accounting(job).active
        report['job_total'] = accounting(job).total
        report['elapsed_seconds'] = time.monotonic() - begin
        report['passed'] &= report['job_active'] == 0 and time.monotonic() < deadline
        checked(K.CloseHandle(job))
        with (output / 'result.json').open('x', encoding='utf-8') as stream:
            json.dump(report, stream, indent=2)
    print(json.dumps({key: report[key] for key in ('passed', 'job_active',
                                                  'elapsed_seconds')}), flush=True)
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    sys.exit(main())
