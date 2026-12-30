#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Execute one frozen DLL probe using the unchanged qualified Job collector."""
import importlib.util
import json
import os
from pathlib import Path
import sys
import time


def need(value, message):
    if not value:
        raise RuntimeError(message)


def load_module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def commands(source, output, tools):
    result = []
    for mode, optimization in [('ordinary', ['-O0']), ('ndebug', ['-O2', '-DNDEBUG'])]:
        folder = output / mode
        common = [str(tools / 'gcc.exe'), '-std=gnu11', '-Wall', '-Wextra', '-Werror',
                  '-g0', '-fno-ident', '-Wl,--no-insert-timestamp',
                  '-I' + str(source / 'include'), *optimization]
        code = str(source / 'tests/unit/windows-device-module-probe.c')
        host = str(folder / 'probe-host.exe')
        result.append((mode + '-host', [*common, '-Wl,--export-all-symbols', code, '-o', host]))
        result.append((mode + '-imports', [str(tools / 'python.exe'), '-I', '-S', '-B',
                       str(source / 'scripts/windows-device-module.py'), '--host', host,
                       '--dlltool', str(tools / 'dlltool.exe'), '--implib', str(folder / 'host.a'),
                       '--header', str(folder / 'probe-host.h')]))
        for tag in ('valid', 'wrong-version', 'wrong-kind', 'missing-entry'):
            result.append((mode + '-' + tag + '-build', [*common, '-DPROBE_DLL',
                '-DPROBE_KIND=' + ('2' if tag == 'wrong-kind' else '1'),
                '-DPROBE_VERSION=' + ('999' if tag == 'wrong-version' else '1'),
                *(['-DPROBE_NO_ENTRY'] if tag == 'missing-entry' else []),
                '-I' + str(folder), '-shared', code, str(folder / 'host.a'),
                '-o', str(folder / (tag + '.dll'))]))
            result.append((mode + '-' + tag + '-run', [host, str(folder / (tag + '.dll')),
                           '@HOST_SHA256@', 'valid' if tag == 'valid' else 'invalid']))
        result.append((mode + '-wrong-host', [host, str(folder / 'valid.dll'), '0' * 64, 'invalid']))
        result.append((mode + '-disabled', [host, str(folder / 'does-not-exist.dll'),
                                           '@HOST_SHA256@', 'disabled']))
    return result


def main():
    import hashlib
    need(len(sys.argv) == 3, 'Expected capsule and reviewed manifest SHA256')
    need(sys.flags.isolated and sys.flags.no_site and sys.dont_write_bytecode,
         'Owner requires Python -I -S -B')
    capsule = Path(sys.argv[1]).resolve(strict=True)
    manifest = capsule / 'plan.json'
    need(hashlib.sha256(manifest.read_bytes()).hexdigest() == sys.argv[2], 'Manifest changed')
    plan = json.loads(manifest.read_bytes())
    need(plan['schema'] == 'windows-device-dll-probe-v2', 'Unknown capsule')
    need(hashlib.sha256(Path(__file__).read_bytes()).hexdigest() == plan['owner_sha256'],
         'Owner changed')
    support_path = capsule / 'qualified-owner.py'
    need(hashlib.sha256(support_path.read_bytes()).hexdigest() ==
         '1d47374786f6cff538b79a9abfc1bb08d3cdc40bfc166078a61c741ef43975f0',
         'Qualified Job owner changed')
    tools = Path(plan['python']).parent
    need(Path(sys.executable).resolve() == Path(plan['python']).resolve(), 'Wrong interpreter')
    for name in ('GCC_EXEC_PREFIX', 'COMPILER_PATH', 'CPATH', 'C_INCLUDE_PATH',
                 'CPLUS_INCLUDE_PATH', 'LIBRARY_PATH', 'COLLECT_GCC_OPTIONS',
                 'GCC_SPECS', 'PYTHONHOME', 'PYTHONPATH', 'PYTHONUSERBASE',
                 'PYTHONSTARTUP', 'PYTHONINSPECT'):
        need(not os.environ.get(name), 'Unsafe compiler/Python override: ' + name)
    need(os.environ.get('PATH') == plan['environment']['PATH'], 'Unsafe owner PATH')
    need(os.environ.get('TEMP') == plan['environment']['TEMP'] and
         os.environ.get('TMP') == plan['environment']['TMP'], 'Unsafe owner TEMP/TMP')
    source, output = capsule / 'src', capsule / 'run'
    expected = commands(source, output, tools)
    need(plan['commands'] == [[name, argv] for name, argv in expected], 'Unreviewed command list')
    support = load_module('qualified_owner', support_path)
    support.K.SetErrorMode(0x8003)
    begin = time.monotonic()
    deadline = begin + 600
    support.check_pins(plan, deadline)
    for path in (capsule, *capsule.parents):
        need(not path.lstat().st_file_attributes & 0x400, 'Reparse output ancestor')
    need(not output.exists(), 'Output is not fresh')
    output.mkdir()
    for directory in ('tmp', 'ordinary', 'ndebug'):
        (output / directory).mkdir()
    helper = load_module('device_module', source / 'scripts/windows-device-module.py')
    report = {'passed': False, 'manifest_sha256': sys.argv[2], 'children': [],
              'before_pins': True, 'cases': [], 'owner_sha256': plan['owner_sha256']}
    job = support.checked(support.K.CreateJobObjectW(None, None))
    try:
        limits = support.Extended()
        limits.basic.flags = 0x2008
        limits.basic.active_limit = 8
        support.checked(support.K.SetInformationJobObject(job, 9, support.C.byref(limits),
                                                         support.C.sizeof(limits)))
        for index, (name, template) in enumerate(expected):
            need(not (capsule.parent / 'HOLD').exists(), 'Execution hold is active')
            need(time.monotonic() < deadline - 90, 'Reserve after-pin/cleanup budget')
            mode = name.split('-')[0]
            host = output / mode / 'probe-host.exe'
            argv = [support.sha(host) if value == '@HOST_SHA256@' else value for value in template]
            row = support.child(job, argv, output, plan['environment'], index, deadline - 90)
            row['name'] = name
            report['children'].append(row)
            need(not row.get('error') and row['terminal'] == 0 and row['active_after'] == 0 and
                 row['reader_threads_closed'] and not row['forced_cleanup'] and
                 all(c['eof'] and not c['error'] for c in row['captures']), 'Child failed; no retry')
            stdout = (output / f'{index}-stdout.log').read_bytes().replace(b'\r\n', b'\n')
            stderr = (output / f'{index}-stderr.log').read_bytes()
            need(not stderr, 'Unexpected stderr')
            if name.endswith('-host') and 'wrong-host' not in name:
                bits, exports = helper.pe_exports(host.read_bytes())
                need(bits == 64 and ('probe_data', True) in exports and
                     ('probe_add', False) in exports, 'Actual PE function/DATA exports missing')
            if name.endswith('-run') or name.endswith(('-wrong-host', '-disabled')):
                wanted = (b'accepted entries=1 initialized=1 function-and-data=ok resident=1\n'
                          if name.endswith('-valid-run') else
                          b'disabled entries=0 initialized=0\n' if name.endswith('-disabled') else
                          b'rejected entries=1 initialized=0 queue=empty unloaded=1 data=unchanged\n')
                need(stdout == wanted, 'Actual native output differs from exact oracle')
                report['cases'].append({'name': name, 'passed': True})
            else:
                need(not stdout, 'Unexpected build output')
        report['products'] = {str(path.relative_to(output)): support.sha(path)
                              for path in output.rglob('*') if path.suffix in ('.exe', '.dll')}
        report['passed'] = True
    except BaseException as error:
        report['error'] = type(error).__name__ + ': ' + str(error)
    finally:
        try:
            support.check_pins(plan, deadline)
            report['after_pins'] = True
        except BaseException as error:
            report['after_pins'] = False
            report['passed'] = False
            report['collection_error'] = type(error).__name__ + ': ' + str(error)
        report['job_active'] = support.accounting(job).active
        report['job_total'] = support.accounting(job).total
        report['passed'] &= report['job_active'] == 0
        support.checked(support.K.CloseHandle(job))
        report['elapsed_seconds'] = time.monotonic() - begin
        with (output / 'report.json').open('x', encoding='utf-8') as stream:
            json.dump(report, stream, indent=2)
    print(json.dumps({'passed': report['passed'], 'children': len(report['children']),
                      'cases': len(report['cases']), 'job_active': report['job_active']}), flush=True)
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    sys.exit(main())
