#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Two-actor, source-reviewed Job accounting diagnostic; no workload payload."""
import os
import sys

if not (sys.flags.isolated and sys.flags.no_site and sys.flags.no_user_site and
        sys.flags.dont_write_bytecode and sys.flags.optimize == 0):
    raise RuntimeError('Expected ordinary isolated no-site no-bytecode owner')
if os.environ.get('MSYSTEM') or getattr(sys, '_use_alt_sep', True):
    raise RuntimeError('Expected native owner context')

import ctypes as C
from ctypes import wintypes as W
import hashlib
import json
from pathlib import Path
import socket
import threading
import time
import uuid


def need(value, message):
    if not value:
        raise RuntimeError(message)


def sha(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


class IdList(C.Structure):
    _fields_ = [('assigned', W.DWORD), ('listed', W.DWORD),
                ('pids', C.c_size_t * 16)]


class Trace:
    def __init__(self, support, job):
        self.support, self.job = support, job
        self.K = support.K
        for name, arguments, result in (
            ('OpenProcess', [W.DWORD, W.BOOL, W.DWORD], W.HANDLE),
            ('IsProcessInJob', [W.HANDLE, W.HANDLE, C.POINTER(W.BOOL)], W.BOOL),
            ('GetProcessTimes', [W.HANDLE] + [C.POINTER(C.c_uint64)] * 4, W.BOOL),
            ('QueryFullProcessImageNameW', [W.HANDLE, W.DWORD, W.LPWSTR,
                                           C.POINTER(W.DWORD)], W.BOOL),
        ):
            function = getattr(self.K, name)
            function.argtypes, function.restype = arguments, result
        self.begin = time.monotonic()
        self.events, self.unknown, self.errors, self.identities = [], [], [], {}
        self.lock = threading.RLock()
        self.stop = threading.Event()
        self.index = None
        self.thread = threading.Thread(target=self.poll, daemon=True)

    def account(self):
        data = self.support.accounting(self.job)
        return {key: getattr(data, key) for key in
                ('user', 'kernel', 'faults', 'total', 'active', 'terminated')}

    def identity(self, pid):
        process = self.K.OpenProcess(0x1000, False, pid)
        if not process:
            raise C.WinError(C.get_last_error())
        try:
            belongs = W.BOOL()
            self.support.checked(self.K.IsProcessInJob(process, self.job,
                                                       C.byref(belongs)))
            need(belongs.value, 'Snapshot process no longer belongs to this Job')
            times = [C.c_uint64() for _ in range(4)]
            self.support.checked(self.K.GetProcessTimes(
                process, *(C.byref(value) for value in times)))
            key = f'{pid}:{times[0].value}'
            if key not in self.identities:
                image = C.create_unicode_buffer(32768)
                length = W.DWORD(len(image))
                self.support.checked(self.K.QueryFullProcessImageNameW(
                    process, 0, image, C.byref(length)))
                self.identities[key] = dict(pid=pid, creation_time=times[0].value,
                                            raw_image=image.value)
            return key
        finally:
            self.support.checked(self.K.CloseHandle(process))

    def snapshot(self, stage, job=None, process=None):
        if job is not None:
            need(job == self.job, 'Observer called for another Job')
        with self.lock:
            need(len(self.events) < 12000, 'Accounting snapshot bound')
            row = dict(stage=stage, index=self.index,
                       relative_seconds=time.monotonic() - self.begin,
                       direct_pid=int(process.pid) if process is not None else None)
            try:
                row['before'] = self.account()
                ids = IdList()
                self.support.checked(self.K.QueryInformationJobObject(
                    self.job, 3, C.byref(ids), C.sizeof(ids), None))
                need(ids.listed <= 16 and ids.assigned <= 16,
                     'Job PID inventory exceeded declared capacity')
                row['assigned'], row['listed'] = ids.assigned, ids.listed
                if ids.assigned != ids.listed:
                    self.unknown.append(dict(stage=stage, index=self.index,
                                             reason='Incomplete Job member list',
                                             assigned=ids.assigned, listed=ids.listed))
                row['pids'] = [int(pid) for pid in ids.pids[:ids.listed]]
                row['identities'] = []
                for pid in row['pids']:
                    try:
                        row['identities'].append(self.identity(pid))
                    except BaseException as error:
                        value = dict(stage=stage, index=self.index, pid=pid,
                                     reason=type(error).__name__ + ': ' + str(error))
                        self.unknown.append(value)
                row['after'] = self.account()
            except BaseException as error:
                row['error'] = type(error).__name__ + ': ' + str(error)
                self.errors.append(row['error'])
            self.events.append(row)

    def poll(self):
        try:
            while not self.stop.wait(.01):
                self.snapshot('poll')
        except BaseException as error:
            self.errors.append(type(error).__name__ + ': ' + str(error))

    def close(self):
        self.stop.set()
        if self.thread.ident is None:
            return True
        self.thread.join(2)
        return not self.thread.is_alive()


def main():
    need(len(sys.argv) == 3, 'Expected capsule and reviewed manifest SHA-256')
    capsule = Path(sys.argv[1]).resolve(strict=True)
    need(sha(capsule / 'plan.json') == sys.argv[2], 'Manifest changed')
    plan = json.loads((capsule / 'plan.json').read_text(encoding='utf-8-sig'))
    need(plan['schema'] == 'esp32-cache-accounting-a1-v1' and
         sha(__file__) == plan['owner_sha256'], 'Wrong accounting source')
    need(Path(sys.executable).resolve() == Path(plan['python']).resolve(),
         'Interpreter changed')
    need(all(os.environ.get(key) == value for key, value in
             plan['owner_environment'].items()), 'Native owner environment changed')
    owner = Path(__file__).resolve().parent
    actual = set()
    pins = plan['namespaces'][str(owner)]
    for root, dirs, files in os.walk(owner):
        for name in dirs + files:
            need(not (Path(root) / name).lstat().st_file_attributes & 0x400,
                 'Reparse owner namespace')
        for name in files:
            path = Path(root) / name
            relative = path.relative_to(owner).as_posix()
            need(relative in pins and sha(path) == pins[relative],
                 'Unreviewed owner before import')
            actual.add(relative)
    need(actual == set(pins), 'Owner membership changed')
    sys.path.insert(0, str(owner))
    import run_esp32_flash_cache_native as support
    from run_esp32_flash_cache_regression import resource_gate, shared_capacity, tap
    from test_esp32_clock_stall import qmp
    support.K.SetErrorMode(0x8003)
    begin = time.monotonic()
    deadline = begin + 120
    support.check_pins(plan, deadline)
    need({str(p) for p in Path(plan['system_dll_directory']).glob('*.exe')
          if p.is_file()} == set(plan['system_exe_files']), 'OS EXE membership changed')
    resources = resource_gate(support, capsule)
    output = capsule / 'run'
    need(not output.exists(), 'Diagnostic output is not fresh')
    for path in (capsule, *capsule.parents):
        need(not path.lstat().st_file_attributes & 0x400, 'Reparse output ancestor')
    output.mkdir()
    (output / 'tmp').mkdir()
    report = dict(passed=False, collection_complete=False, classification_complete=False,
                  manifest_sha256=sys.argv[2], resources=resources, before_pins=True,
                  children=[], qmp={}, unknown=[])
    trace = Trace(support, None)
    job = support.checked(support.K.CreateJobObjectW(None, None))
    trace.job = job
    qmp_thread = None
    try:
        limits = support.Extended()
        limits.basic.flags, limits.basic.active_limit = 0x2008, 8
        support.checked(support.K.SetInformationJobObject(
            job, 9, C.byref(limits), C.sizeof(limits)))
        trace.snapshot('initial')
        trace.thread.start()
        trace.index = 0
        native = [str(capsule / 'inputs/test-esp32-flash-cache.exe')]
        need(native == plan['native_argv'], 'Native diagnostic vector changed')
        need(time.monotonic() + 30 < deadline - 30, 'Diagnostic collection reserve')
        record = support.child(job, native,
                               output, plan['environment'], 0, deadline - 30,
                               timeout_seconds=30, observer=trace.snapshot)
        report['children'].append(record)
        need(not record.get('error') and record['terminal'] == 0,
             'Native accounting actor failed')
        tap((output / '0-stdout.log').read_text(encoding='ascii'), 9)
        trace.snapshot('native_collected')
        report['capacity'] = shared_capacity(plan)
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            listener.listen(1)
            listener.settimeout(5)
            nonce = 'accounting-' + uuid.uuid4().hex
            argv = [str(capsule / 'inputs/qemu-system-riscv32.exe'),
                    '-machine', 'none', '-S', '-nodefaults', '-no-user-config',
                    '-accel', 'tcg,thread=single', '-display', 'none',
                    '-serial', 'none', '-monitor', 'none', '-nic', 'none',
                    '-audio', 'none', '-name', nonce, '-qmp',
                    f'tcp:127.0.0.1:{listener.getsockname()[1]}']
            need(argv[:argv.index('-name')] == plan['qemu_argv_prefix'],
                 'Constructor diagnostic vector changed')

            def control():
                try:
                    with listener.accept()[0] as connection:
                        connection.settimeout(3)
                        with connection.makefile('rwb') as stream:
                            need('QMP' in json.loads(stream.readline(65536)),
                                 'QMP greeting')
                            qmp(stream, 'qmp_capabilities')
                            need(qmp(stream, 'query-name')['name'] == nonce,
                                 'QMP owner identity')
                            need(not qmp(stream, 'query-status')['running'],
                                 'Stopped constructor required')
                            need(qmp(stream, 'query-cpus-fast') == [],
                                 'Machine none must have no CPUs')
                            qmp(stream, 'quit')
                            report['qmp']['natural_quit_ack'] = True
                except BaseException as error:
                    report['qmp']['error'] = type(error).__name__ + ': ' + str(error)

            trace.index = 1
            qmp_thread = threading.Thread(target=control, daemon=True)
            qmp_thread.start()
            need(time.monotonic() + 30 < deadline - 30, 'Diagnostic collection reserve')
            record = support.child(job, argv, output, plan['environment'], 1,
                                   deadline - 30, timeout_seconds=30,
                                   observer=trace.snapshot)
            report['children'].append(record)
            qmp_thread.join(2)
            need(not qmp_thread.is_alive() and not report['qmp'].get('error') and
                 report['qmp'].get('natural_quit_ack') and not record.get('error') and
                 record['terminal'] == 0, 'QMP/constructor collection failed')
        trace.snapshot('constructor_collected')
        report['collection_complete'] = True
    except BaseException as error:
        report['error'] = type(error).__name__ + ': ' + str(error)
    finally:
        report['trace_thread_closed'] = trace.close()
        if qmp_thread is not None and qmp_thread.ident is not None:
            qmp_thread.join(2)
        report['qmp_thread_closed'] = qmp_thread is None or not qmp_thread.is_alive()
        report['job_active'] = support.accounting(job).active
        report['job_total'] = support.accounting(job).total
        report['job_limit_terminated'] = support.accounting(job).terminated
        report['events'], report['identities'] = trace.events, trace.identities
        report['unknown'] = trace.unknown
        report['trace_errors'] = trace.errors
        authority = {str(Path(path).resolve()).casefold(): digest for path, digest
                     in plan['image_pins'].items()}
        roles = {str((capsule / 'inputs' / name).resolve()).casefold(): role
                 for name, role in (('test-esp32-flash-cache.exe', 'native-cache'),
                                    ('qemu-system-riscv32.exe', 'machine-none'))}
        for value in report['identities'].values():
            value.update(role='unknown', image_authority=False)
            try:
                image = str(Path(value['raw_image']).resolve()).casefold()
                value['role'] = roles.get(image, 'unknown')
                value['image_authority'] = image in authority
                if image in authority:
                    value['current_image_sha256'] = sha(value['raw_image'])
                    value['image_bytes_match'] = value['current_image_sha256'] == authority[image]
            except BaseException as error:
                value['classification_error'] = type(error).__name__ + ': ' + str(error)
        report['unidentified_accounting_count'] = report['job_total'] - len(trace.identities)
        report['job_total_is_guest_count'] = False
        report['classification_complete'] = (
            report['trace_thread_closed'] and report['qmp_thread_closed'] and
            not trace.unknown and not trace.errors and
            report['unidentified_accounting_count'] == 0 and
            sorted(v['role'] for v in trace.identities.values()) ==
            ['machine-none', 'native-cache'] and
            all(v.get('image_bytes_match') for v in trace.identities.values()))
        try:
            support.check_pins(plan, deadline)
            need({str(p) for p in Path(plan['system_dll_directory']).glob('*.exe')
                  if p.is_file()} == set(plan['system_exe_files']), 'OS EXE set changed')
            report['after_pins'] = True
        except BaseException as error:
            report['after_pins'] = False
            report['collection_error'] = type(error).__name__ + ': ' + str(error)
        report['elapsed_seconds'] = time.monotonic() - begin
        report['passed'] = (report['collection_complete'] and report['classification_complete']
                            and report['trace_thread_closed'] and report['qmp_thread_closed']
                            and report['job_active'] == 0 and report['job_limit_terminated'] == 0
                            and report['after_pins']
                            and time.monotonic() < deadline)
        support.checked(support.K.CloseHandle(job))
        raw = json.dumps(report, indent=2).encode('utf-8')
        need(len(raw) <= 8 * 1024**2, 'Diagnostic report bound')
        with (output / 'result.json').open('xb') as stream:
            need(stream.write(raw) == len(raw), 'Short diagnostic receipt write')
    print(json.dumps({key: report[key] for key in ('passed', 'classification_complete',
                                                  'job_active', 'job_total')}), flush=True)
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    sys.exit(main())
