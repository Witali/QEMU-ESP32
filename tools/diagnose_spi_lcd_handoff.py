#!/usr/bin/env python3
"""One bounded fatal-stop observation of a frozen ESP32 SPI control.

Diagnostic only: no firmware/model patch and no full-suite acceptance claim.
All raw UART, screenshots, register dumps and debugger output remain local.
Run only in an explicitly released target window.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import threading
import time

sys.dont_write_bytecode = True
QEMU_SHA = 'b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf'
FLASH_SHA = '5036dffd0f5b28a2423cbfaa49883bd5c3b0d2c8d2fc21964ccd183bf8c874fa'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def free_port():
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        return listener.getsockname()[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('frozen-run', 'elf', 'gdb', 'app-source', 'out'):
        parser.add_argument('--' + name, required=True, type=Path)
    parser.add_argument('--deadline', type=int, default=180, choices=range(30, 301), metavar='SECONDS')
    args = parser.parse_args()
    task = Path(__file__).resolve().parents[1]
    out = args.out.resolve()
    if not out.is_relative_to((task / '.build').resolve()):
        raise RuntimeError('Diagnostic output must remain in this task .build')
    frozen = json.loads(args.frozen_run.read_text())
    command = list(frozen['command'])
    qemu = Path(command[0]).resolve(strict=True)
    if sha(qemu) != QEMU_SHA or frozen['qemu_sha256'] != QEMU_SHA:
        raise RuntimeError('Pinned b9 executable mismatch')
    if ('-snapshot' not in command or command[command.index('-display') + 1] != 'none'
            or command[command.index('-nic') + 1] != 'none'
            or not command[command.index('-audiodev') + 1].startswith('none')):
        raise RuntimeError('Only the frozen headless snapshot/audio-none control is admitted')
    if any(flag in command for flag in ('-gdb', '-S')):
        raise RuntimeError('Frozen command already contains debugger settings')
    drives = [Path(command[i + 1].split('file=', 1)[1].split(',', 1)[0]).resolve(strict=True)
              for i, value in enumerate(command) if value == '-drive']
    flash = next(p for p in drives if p.name == 'flash.bin')
    if sha(flash) != FLASH_SHA:
        raise RuntimeError('Frozen unified image mismatch')
    elf, debugger = args.elf.resolve(strict=True), args.gdb.resolve(strict=True)
    app = args.app_source.resolve(strict=True)
    out.mkdir(parents=True, exist_ok=False)
    inputs = {str(p): sha(p) for p in [qemu, flash, elf, debugger, args.frozen_run.resolve(), Path(__file__).resolve(), *drives]}
    sys.path.insert(0, str(app / 'qemu'))
    from run import QMP, wait_until, read_ppm
    from original_engine_test import smoke_test
    for name in ('run.py', 'original_engine_test.py', 'work_shutdown.py'):
        p = app / 'qemu' / name
        inputs[str(p)] = sha(p)
    qmp_port, gdb_port = free_port(), free_port()
    command[command.index('-serial') + 1] = 'file:' + (out / 'uart.log').as_posix()
    command[command.index('-qmp') + 1] = f'tcp:127.0.0.1:{qmp_port},server=on,wait=off'
    command += ['-S', '-gdb', f'tcp:127.0.0.1:{gdb_port}']
    marker, release = out / 'fatal-stop.json', out / 'release-debugger'
    queries = ['info threads', 'info args', 'thread apply all bt 12',
               'thread apply all info registers pc ps a1 a2 a10',
               'p/x *(XtExcFrame *)frame',
               'p pxCurrentTCBs[0]->pcTaskName', 'p pxCurrentTCBs[1]->pcTaskName',
               'p/x bus_driver_ctx[1]', 'p/x *bus_driver_ctx[1]',
               'p/x *bus_driver_ctx[1]->bus_attr->lock',
               'p/x bus_driver_ctx[2]', 'p/x *bus_driver_ctx[2]',
               'p/x *bus_driver_ctx[2]->bus_attr->lock',
               "p/x 'pm_lcd.c'::active_transfer",
               "p/x 'pm_field_present.c'::field"]
    script = ['set pagination off', 'set confirm off', 'set print elements 32',
              'set remotetimeout 10', 'file ' + elf.as_posix(),
              f'target remote 127.0.0.1:{gdb_port}', 'hbreak __assert_func',
              'hbreak xt_unhandled_exception', 'continue', 'echo DIAGNOSTIC_FATAL_STOP\\n',
              'python', 'import gdb,json,time,pathlib',
              'queries=' + repr(queries), 'results=[]',
              'for command in queries:',
              '    try:', '        value=gdb.execute(command,to_string=True)',
              '        results.append({"query":command,"output":value})',
              '    except Exception as exc:',
              '        results.append({"query":command,"error":str(exc)})',
              'capture={"function":gdb.newest_frame().name(),"pc":gdb.newest_frame().pc(),"results":results}',
              'pathlib.Path(' + repr(marker.as_posix()) + ').write_text(json.dumps(capture,indent=2))',
              'limit=time.perf_counter()+20',
              'while not pathlib.Path(' + repr(release.as_posix()) + ').exists() and time.perf_counter()<limit:',
              '    time.sleep(.05)', 'end', 'disconnect', 'quit']
    gdb_commands = out / 'observe.gdb'
    gdb_commands.write_text('\n'.join(script) + '\n')
    (out / 'command.json').write_text(json.dumps(command, indent=2) + '\n')
    environment = os.environ.copy()
    environment['PATH'] = 'C:/Work/QEMU-ESP32/bin;' + environment['PATH']
    for name in ('SDL_QEMU_WASAPI_RAW', 'SDL_AUDIODRIVER'):
        environment.pop(name, None)
    vm = gdb_process = monitor = None
    engine = {}
    report = dict(scope='One unchanged-image fatal-stop diagnostic; no acceptance pass',
                  full_suite_accepted=False, inputs_before=inputs, debugger_command_sha256=sha(gdb_commands))
    started = time.perf_counter()
    try:
        with (out / 'qemu.log').open('wb') as log:
            vm = subprocess.Popen(command, stdout=log, stderr=log, cwd=app, env=environment,
                                  creationflags=subprocess.CREATE_NO_WINDOW)
        deadline = time.perf_counter() + 10
        while time.perf_counter() < deadline:
            try:
                monitor = QMP(qmp_port)
                break
            except OSError:
                if vm.poll() is not None:
                    raise RuntimeError('Owned QEMU exited during startup')
                time.sleep(.05)
        if monitor is None:
            raise RuntimeError('Owned QMP did not open')
        monitor.close()
        monitor = None  # The unchanged engine controller owns the single QMP client.
        with (out / 'gdb.log').open('wb') as log:
            gdb_process = subprocess.Popen([str(debugger), '--nx', '--batch', '-x', str(gdb_commands)],
                                          stdout=log, stderr=log, cwd=out, env=environment,
                                          creationflags=subprocess.CREATE_NO_WINDOW)

        def exercise():
            try:
                engine['returned'] = smoke_test(vm, qmp_port, out, flash, QMP, wait_until, read_ppm)
            except Exception as exc:
                engine['error_type'] = type(exc).__name__
        thread = threading.Thread(target=exercise, daemon=True)
        thread.start()
        while time.perf_counter() - started < args.deadline:
            if marker.exists():
                capture = json.loads(marker.read_text())
                report['fatal_stop_captured'] = capture['function'] in ('__assert_func', 'xt_unhandled_exception')
                report['fatal_function'] = capture['function']
                break
            if vm.poll() is not None or gdb_process.poll() is not None:
                report['premature_process_exit'] = True
                break
            if any(p.stat().st_size > 16 * 1024 * 1024 for p in out.glob('*.log')):
                raise RuntimeError('Diagnostic log exceeded bound')
            time.sleep(.05)
        else:
            report['deadline_reached_without_fatal_stop'] = True
        report['engine_controller'] = dict(engine)
    finally:
        if vm and vm.poll() is None:
            # This is an intentional pre-panic debug halt, not a completed run.
            # The original controller owns QMP; stop our snapshot VM directly.
            vm.terminate()
            vm.wait(timeout=5)
            report['shutdown'] = 'terminate-owned-snapshot-diagnostic-not-completed-suite'
        release.write_text('Owned VM has stopped.\n')
        if gdb_process and gdb_process.poll() is None:
            try:
                gdb_process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                gdb_process.terminate()
                gdb_process.wait(timeout=5)
        if monitor:
            monitor.close()
        if 'thread' in locals():
            thread.join(timeout=2)
            report['engine_controller_joined'] = not thread.is_alive()
        report['owned_processes_stopped'] = (vm is None or vm.poll() is not None) and (gdb_process is None or gdb_process.poll() is not None)
        report['elapsed_host_s'] = time.perf_counter() - started
        report['inputs_unchanged'] = all(sha(Path(p)) == value for p, value in inputs.items())
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: v for k, v in report.items() if k not in ('inputs_before',)}))
    return 0 if report.get('fatal_stop_captured') and report['owned_processes_stopped'] and report['inputs_unchanged'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
