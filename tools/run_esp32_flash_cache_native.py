#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Execute only the separately reviewed, four-child Flash-cache N1 capsule.

No preparation, compiler discovery, retry, SDK or guest launch is implemented.
All required gates remain active under optimization. The caller must obtain
the reviewer's exact source/tool/resource admission before invoking this file.
"""
import ctypes as C
from ctypes import wintypes as W
import hashlib
import json
import msvcrt
import os
from pathlib import Path
import subprocess
import sys
import threading
import time


def need(value, message):
    if not value:
        raise RuntimeError(message)


def sha(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda: stream.read(1048576), b''):
            h.update(block)
    return h.hexdigest()


def ordinary(path):
    p = Path(path)
    need(p.is_file() and not p.is_symlink(), 'Nonregular input')
    need(not (p.lstat().st_file_attributes & 0x400), 'Reparse input')


def check_pins(plan, deadline):
    system_dlls = Path(plan['system_dll_directory'])
    actual_dlls = {str(p) for p in system_dlls.glob('*.dll') if p.is_file()}
    need(actual_dlls == set(plan['system_dll_files']), 'OS DLL membership changed')
    for root_name, pins in plan['namespaces'].items():
        root = Path(root_name)
        need(not (root.lstat().st_file_attributes & 0x400), 'Reparse root')
        actual = set()
        for directory, subdirs, files in os.walk(root, followlinks=False):
            for name in subdirs:
                p = Path(directory, name)
                need(not (p.lstat().st_file_attributes & 0x400), 'Reparse namespace')
            for name in files:
                p = Path(directory, name)
                ordinary(p)
                need(time.monotonic() < deadline, 'Input collection deadline')
                rel = p.relative_to(root).as_posix()
                actual.add(rel)
                need(pins.get(rel) == sha(p), 'Namespace file changed')
        need(actual == set(pins), 'Namespace membership changed')
    for name, expected in plan['files'].items():
        need(time.monotonic() < deadline, 'Input collection deadline')
        ordinary(name)
        need(sha(name) == expected, 'Selected input changed')


class Basic(C.Structure):
    _fields_ = [('process_time', C.c_int64), ('job_time', C.c_int64),
                ('flags', W.DWORD), ('min_ws', C.c_size_t),
                ('max_ws', C.c_size_t), ('active_limit', W.DWORD),
                ('affinity', C.c_size_t), ('priority', W.DWORD),
                ('scheduling', W.DWORD)]


class Io(C.Structure):
    _fields_ = [(name, C.c_uint64) for name in
                ('read_ops', 'write_ops', 'other_ops',
                 'read_bytes', 'write_bytes', 'other_bytes')]


class Extended(C.Structure):
    _fields_ = [('basic', Basic), ('io', Io),
                ('process_memory', C.c_size_t), ('job_memory', C.c_size_t),
                ('peak_process', C.c_size_t), ('peak_job', C.c_size_t)]


class Startup(C.Structure):
    _fields_ = [('cb', W.DWORD), ('reserved', W.LPWSTR), ('desktop', W.LPWSTR),
                ('title', W.LPWSTR), ('x', W.DWORD), ('y', W.DWORD),
                ('xsize', W.DWORD), ('ysize', W.DWORD),
                ('xchars', W.DWORD), ('ychars', W.DWORD),
                ('fill', W.DWORD), ('flags', W.DWORD),
                ('show', W.WORD), ('reserved2size', W.WORD),
                ('reserved2', C.POINTER(C.c_ubyte)),
                ('stdin', W.HANDLE), ('stdout', W.HANDLE), ('stderr', W.HANDLE)]


class StartupEx(C.Structure):
    _fields_ = [('startup', Startup), ('attributes', C.c_void_p)]


class Process(C.Structure):
    _fields_ = [('process', W.HANDLE), ('thread', W.HANDLE),
                ('pid', W.DWORD), ('tid', W.DWORD)]


class Accounting(C.Structure):
    _fields_ = [(name, C.c_int64) for name in
                ('user', 'kernel', 'period_user', 'period_kernel')] + [
                (name, W.DWORD) for name in
                ('faults', 'total', 'active', 'terminated')]


K = C.WinDLL('kernel32', use_last_error=True)
SIGNATURES = {
    'CreateJobObjectW': ([C.c_void_p, W.LPCWSTR], W.HANDLE),
    'SetInformationJobObject': ([W.HANDLE, C.c_int, C.c_void_p, W.DWORD], W.BOOL),
    'QueryInformationJobObject': ([W.HANDLE, C.c_int, C.c_void_p, W.DWORD,
                                  C.c_void_p], W.BOOL),
    'AssignProcessToJobObject': ([W.HANDLE, W.HANDLE], W.BOOL),
    'InitializeProcThreadAttributeList': ([C.c_void_p, W.DWORD, W.DWORD,
                                         C.POINTER(C.c_size_t)], W.BOOL),
    'UpdateProcThreadAttribute': ([C.c_void_p, W.DWORD, C.c_size_t, C.c_void_p,
                                  C.c_size_t, C.c_void_p, C.c_void_p], W.BOOL),
    'DeleteProcThreadAttributeList': ([C.c_void_p], None),
    'CreateProcessW': ([W.LPCWSTR, W.LPWSTR, C.c_void_p, C.c_void_p, W.BOOL,
                       W.DWORD, C.c_void_p, W.LPCWSTR,
                       C.POINTER(StartupEx), C.POINTER(Process)], W.BOOL),
    'ResumeThread': ([W.HANDLE], W.DWORD),
    'WaitForSingleObject': ([W.HANDLE, W.DWORD], W.DWORD),
    'GetExitCodeProcess': ([W.HANDLE, C.POINTER(W.DWORD)], W.BOOL),
    'TerminateJobObject': ([W.HANDLE, W.UINT], W.BOOL),
    'TerminateProcess': ([W.HANDLE, W.UINT], W.BOOL),
    'CloseHandle': ([W.HANDLE], W.BOOL),
    'SetErrorMode': ([W.UINT], W.UINT),
}
for _name, (_args, _result) in SIGNATURES.items():
    getattr(K, _name).argtypes = _args
    getattr(K, _name).restype = _result


def checked(value):
    if not value:
        raise C.WinError(C.get_last_error())
    return value


def accounting(job):
    state = Accounting()
    checked(K.QueryInformationJobObject(job, 1, C.byref(state),
                                         C.sizeof(state), None))
    return state


def child(job, argv, cwd, env, index, deadline, *, timeout_seconds=30,
          output_limit=1048576, observer=None):
    record = {'index': index, 'argv': argv, 'started': False,
              'terminal': None, 'timed_out': False, 'forced_cleanup': False}
    pi = Process()
    attributes = None
    attributes_ready = False
    threads = []
    captures = []
    write_fds = []
    null = None
    assigned = False
    try:
        si = StartupEx()
        si.startup.cb = C.sizeof(si)
        si.startup.flags = 0x100
        null = open(os.devnull, 'rb')
        handles = [msvcrt.get_osfhandle(null.fileno())]
        for label in ('stdout', 'stderr'):
            read_fd, write_fd = os.pipe()
            write_fds.append(write_fd)
            handles.append(msvcrt.get_osfhandle(write_fd))
            capture = {'eof': False, 'bytes': 0, 'error': None}
            captures.append(capture)

            def drain(fd=read_fd, result=capture, stream_name=label):
                try:
                    with os.fdopen(fd, 'rb') as source, \
                            (cwd / f'{index}-{stream_name}.log').open('xb') as out:
                        while True:
                            block = source.read(8192)
                            if not block:
                                result['eof'] = True
                                break
                            result['bytes'] += len(block)
                            need(result['bytes'] <= output_limit, 'Child output bound')
                            out.write(block)
                except BaseException as error:
                    result['error'] = type(error).__name__

            thread = threading.Thread(target=drain, daemon=True)
            threads.append(thread)
            thread.start()
        for handle in handles:
            os.set_handle_inheritable(handle, True)
        si.startup.stdin, si.startup.stdout, si.startup.stderr = handles
        size = C.c_size_t()
        K.InitializeProcThreadAttributeList(None, 1, 0, C.byref(size))
        need(size.value > 0 and C.get_last_error() == 122, 'Attribute sizing')
        attributes = C.create_string_buffer(size.value)
        checked(K.InitializeProcThreadAttributeList(attributes, 1, 0,
                                                     C.byref(size)))
        attributes_ready = True
        handle_array = (W.HANDLE * 3)(*handles)
        checked(K.UpdateProcThreadAttribute(attributes, 0, 0x20002,
            C.cast(handle_array, C.c_void_p), C.sizeof(handle_array), None, None))
        si.attributes = C.cast(attributes, C.c_void_p)
        block = C.create_unicode_buffer('\0'.join(f'{k}={v}' for k, v in
            sorted(env.items(), key=lambda item: item[0].upper())) + '\0\0')
        command = C.create_unicode_buffer(subprocess.list2cmdline(argv))
        checked(K.CreateProcessW(argv[0], command, None, None, True,
            0x08080404, block, str(cwd), C.byref(si), C.byref(pi)))
        for fd in write_fds:
            os.close(fd)
        write_fds.clear()
        if observer is not None:
            observer('before_assignment', job, pi)
        checked(K.AssignProcessToJobObject(job, pi.process))
        assigned = True
        if observer is not None:
            observer('after_assignment', job, pi)
        record.update(started=True, pid=pi.pid)
        if observer is not None:
            observer('before_resume', job, pi)
        need(K.ResumeThread(pi.thread) != 0xffffffff, 'ResumeThread failed')
        if observer is not None:
            observer('after_resume', job, pi)
        end = min(deadline, time.monotonic() + timeout_seconds)
        while True:
            state = K.WaitForSingleObject(pi.process, 100)
            need(state in (0, 258), 'Process wait failed')
            if state == 0:
                break
            if time.monotonic() >= end or any(c['error'] for c in captures):
                record['timed_out'] = time.monotonic() >= end
                raise RuntimeError('Child deadline/output bound')
        if observer is not None:
            observer('before_terminal_collection', job, pi)
        terminal = W.DWORD()
        checked(K.GetExitCodeProcess(pi.process, C.byref(terminal)))
        record['terminal'] = terminal.value
        if observer is not None:
            observer('after_terminal_collection', job, pi)
        close_end = min(deadline, time.monotonic() + 2)
        while accounting(job).active and time.monotonic() < close_end:
            time.sleep(.02)
        need(accounting(job).active == 0, 'Child descendants remain')
        for thread in threads:
            thread.join(max(0, close_end - time.monotonic()))
        need(not any(thread.is_alive() for thread in threads),
             'Reader threads remain after join')
        need(all(c['eof'] and not c['error'] for c in captures), 'Missing actual EOF')
        need(terminal.value == 0, 'Nonzero child terminal')
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        if pi.process and (not assigned or accounting(job).active):
            record['forced_cleanup'] = True
            checked(K.TerminateJobObject(job, 125) if assigned else
                    K.TerminateProcess(pi.process, 125))
            need(K.WaitForSingleObject(pi.process, 2000) == 0, 'Cleanup wait failed')
    finally:
        for fd in write_fds:
            os.close(fd)
        if attributes_ready:
            K.DeleteProcThreadAttributeList(attributes)
        if null is not None:
            null.close()
        for thread in threads:
            thread.join(2)
        record['reader_threads_closed'] = not any(
            thread.is_alive() for thread in threads)
        if not record['reader_threads_closed']:
            record['error'] = 'Reader threads did not terminate'
        for handle in (pi.thread, pi.process):
            if handle:
                checked(K.CloseHandle(handle))
        record['captures'] = captures
        record['active_after'] = accounting(job).active
    return record


def main():
    need(len(sys.argv) == 3, 'Expected capsule path and reviewed manifest SHA-256')
    capsule = Path(sys.argv[1]).resolve(strict=True)
    manifest = capsule / 'plan.json'
    need(sha(manifest) == sys.argv[2], 'Reviewed manifest hash mismatch')
    plan = json.loads(manifest.read_text(encoding='utf-8-sig'))
    K.SetErrorMode(0x8003)  # This owner process: suppress critical/crash dialogs.
    need(plan['schema'] == 'esp32-flash-native-n1-v1', 'Unknown capsule')
    need(sha(__file__) == plan['owner_sha256'], 'Owner source changed')
    need(Path(sys.executable).resolve() == Path(plan['python']).resolve(),
         'Unreviewed interpreter')
    output = capsule / 'run'
    source = capsule / 'src'
    compiler = str(Path(plan['python']).with_name('gcc.exe'))
    common = ['-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
              '-I', str(source / 'tests/unit/esp32-timing-standalone'),
              '-I', str(source / 'include'),
              str(source / 'hw/xtensa/esp32_flash_cache.c'),
              str(source / 'tests/unit/test-esp32-flash-cache.c')]
    expected_commands = [
        [compiler] + common + ['-o', str(output / 'ordinary.exe')],
        [compiler, '-DNDEBUG'] + common + ['-o', str(output / 'ndebug.exe')],
        [str(output / 'ordinary.exe')], [str(output / 'ndebug.exe')],
    ]
    need(plan['commands'] == expected_commands, 'Exact four-child argv mismatch')
    begin = time.monotonic()
    deadline = begin + 120
    check_pins(plan, deadline)
    need(time.monotonic() < deadline, 'Preflight deadline')
    for p in (capsule, *capsule.parents):
        need(not (p.lstat().st_file_attributes & 0x400), 'Reparse output ancestor')
    output.mkdir(exist_ok=False)
    (output / 'tmp').mkdir()
    expected_output = b'1..9\n' + b''.join(f'ok {i}\n'.encode() for i in range(1, 10))
    report = {'source': plan['source'], 'manifest_sha256': sys.argv[2],
              'children': [], 'passed': False, 'before_pins': True,
              'owner_sha256': plan['owner_sha256'],
              'input_files': len(plan['files']) + sum(
                  len(pins) for pins in plan['namespaces'].values())}
    job = checked(K.CreateJobObjectW(None, None))
    try:
        limits = Extended()
        limits.basic.flags = 0x2008  # Kill-on-close, active-process limit.
        limits.basic.active_limit = 8
        checked(K.SetInformationJobObject(job, 9, C.byref(limits), C.sizeof(limits)))
        for index, argv in enumerate(plan['commands']):
            record = child(job, argv, output, plan['environment'], index, deadline)
            report['children'].append(record)
            need(not record.get('error') and record['active_after'] == 0 and
                 record['reader_threads_closed'],
                 'Child family failed; no retry')
            stdout = (output / f'{index}-stdout.log').read_bytes().replace(b'\r\n', b'\n')
            stderr = (output / f'{index}-stderr.log').read_bytes()
            need(stdout == (b'' if index < 2 else expected_output) and not stderr,
                 'Actual child output differs from exact oracle')
        report['products'] = {name: sha(output / name)
                              for name in ('ordinary.exe', 'ndebug.exe')}
        need(time.monotonic() < deadline, 'Whole family deadline')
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
        if report['job_active']:
            report['passed'] = False
        report['job_total'] = accounting(job).total
        report['elapsed_seconds'] = time.monotonic() - begin
        checked(K.CloseHandle(job))
        with (output / 'result.json').open('x', encoding='utf-8') as out:
            json.dump(report, out, indent=2)
    print(json.dumps({'passed': report['passed'], 'children': len(report['children']),
                      'job_active': report['job_active']}), flush=True)
    return 0 if report['passed'] and report['job_active'] == 0 else 1


if __name__ == '__main__':
    sys.exit(main())
