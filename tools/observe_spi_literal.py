#!/usr/bin/env python3
"""One retained A2 guest. Only --execute starts a target under the serial owner."""
import importlib.util
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import threading
import time

sys.dont_write_bytecode = True
import observe_spi_assert_stop as debug
import observe_spi_reset_pause as owner

spi = owner.spi
BASE = Path(__file__).resolve().parents[1]
SOURCE = '77b8045e50493c7116f48e4a4ed1bd12c28c9f25'
SHA = {
    'receipt': '2dd6759e563564d58b3ea3ba998624ecdec192aa017a10553d73058ff66e6689',
    'elf': '5455f7b4f4b92dc0e4479eef2041932b8516a1b1190d22d4cb592029cd85d6f3',
    'flash': 'f4f5617e2d7fee166f0bb8f04e631cf53ef82dd88375e3a48cf4b17252b77f2a',
    'sd': '424bfe5ae8c5dc2f1d0531d406f81ed6bd3f29d255c4cbee1d38fd88925a5c1e',
    'qemu': spi.QEMU_SHA,
    'runner': '151f48a5043c0f2045ff4d836545764f276fe8dc0942f4c4d955b57a139f626f',
    'lock': 'f440987daedea86d0bd59fc5faa0ab6a056fddec13f5f8f9dfc728dabe0c431a',
    'master': 'a1c65d5f9ac3338a146ff5c3cb191b2eab0986bc885acefe36a29e3dd62f9c59',
    'lcd': '230e05edb44c095fa1a10dbf8fc67444ac390a48ae3c1950efcb40a8438606db',
}
IMPORTS = {
    'runner': 'research/hybrid-sprites/qemu_frame_cpu.py',
    'frame': 'research/hybrid-sprites/observe_frame_cpu.py',
    'helper': 'research/graphics-attribution/qemu_probe.py',
    'runtime': 'qemu/run.py', 'engine': 'qemu/original_engine_test.py',
    'board': 'qemu/cyd_board.py', 'clock': 'qemu/sd_timing.py',
    'shutdown': 'qemu/work_shutdown.py', 'audio': 'tools/audio_continuity.py',
}
SCALARS = {
    'spi_host_t': ('id', 'cur_cs', 'bus_attr', 'device_acquiring_lock', 'polling'),
    'spi_bus_attr_t': ('lock',),
    'spi_bus_lock_t': ('status', 'acquiring_dev', 'in_isr', 'acq_dev_bg_active', 'host_id'),
    'pm_lcd_transfer_t': ('x', 'y', 'width', 'height', 'next_y', 'stripe', 'pending', 'ok'),
    'field_state': ('words', 'phase', 'submitted', 'completed', 'errors', 'transfer_started'),
}
PC, LITERAL, EXPR = 0x400841b2, 0x400808d0, 0x3f40a62c
CODE = bytes.fromhex('82221926680e d1c7f1 c1c4f1 a1c1f1 b2a3ff 252f04')
SIGNATURE = 'spi_intr spi_master.c:1023 (host->cur_cs == DEV_NUM_MAX)'
WATCH = f'3,{LITERAL:x},4'
READ_CODE = f'm{PC-6:x},{len(CODE):x}'
READ_LITERAL = f'm{LITERAL:x},4'
BOUNDS = (180, 190, 10, 15, 10)


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def check_elf(path):
    from elftools.elf.elffile import ELFFile
    with path.open('rb') as stream:
        elf = ELFFile(stream)
        symbols = elf.get_section_by_name('.symtab')
        fn, = symbols.get_symbol_by_name('spi_intr')
        target, = symbols.get_symbol_by_name('__assert_func')
        require(fn['st_value'] == 0x40084110 and fn['st_size'] >= 0xb1, 'ISR extent')
        require(target['st_value'] == 0x400884b0 and
                debug.call8_target(CODE[-3:], PC + 12) == target['st_value'], 'CALL8 target')

        def get(address, size):
            rows = [s for s in elf.iter_segments() if s['p_type'] == 'PT_LOAD' and
                    s['p_vaddr'] <= address < address + size <= s['p_vaddr'] + s['p_filesz']]
            segment, = rows
            start = address - segment['p_vaddr']
            return segment.data()[start:start + size]

        require(get(PC - 6, len(CODE)) == CODE, 'failed condition and CALL8')
        require(get(LITERAL, 4) == EXPR.to_bytes(4, 'little'), 'literal value')
        expr = b'host->cur_cs == DEV_NUM_MAX\0'
        require(get(EXPR, len(expr)) == expr, 'wrong assertion')
        # Scan every byte alignment in executable loads in L32R backward range.
        refs = []
        for segment in elf.iter_segments():
            base = segment['p_vaddr']
            if segment['p_type'] != 'PT_LOAD' or not segment['p_flags'] & 1:
                continue
            first = max(0, LITERAL - base)
            last = min(segment['p_filesz'] - 2, LITERAL + 0x40001 - base)
            if first >= last:
                continue
            data = segment.data()
            for i in range(first, last):
                if data[i] & 15 == 1:
                    imm = int.from_bytes(data[i+1:i+3], 'little') - 65536
                    if ((base + i + 3) & ~3) + 4 * imm == LITERAL:
                        refs.append(base + i)
        require(refs == [PC], 'ambiguous literal reference')

    layout = spi.elf_layout(path)
    require(layout['elf_sha256'] == SHA['elf'], 'ELF changed')
    types, symbols = layout['types'], layout['symbols']
    for kind, spec in types.items():
        require(0 < spec['bytes'] <= 4096, 'unbounded type')
        for field in spec['fields'].values():
            require(0 <= field['offset'] < field['offset'] + field['bytes'] <= spec['bytes'],
                    'field bounds')
    for kind, names in SCALARS.items():
        for name in names:
            require(types[kind]['fields'][name]['bytes'] in (1, 2, 4), 'non-scalar field')
    require(types['spi_host_t']['fields']['cur_cs'] == {'offset': 100, 'bytes': 4},
            'cur_cs must match L32I a8, a2, 100')
    require(types['tskTaskControlBlock']['fields']['pcTaskName']['bytes'] == 16, 'task names')
    for symbol in symbols.values():
        require(0x3ff80000 <= symbol['address'] < symbol['address'] + symbol['bytes'] <= 0x40000000
                and symbol['bytes'] <= 4096, 'symbol bounds')
    require(symbols['active_transfer']['bytes'] == 4 and symbols['bus_driver_ctx']['bytes'] >= 12
            and symbols['pxCurrentTCBs']['bytes'] >= 8
            and symbols['field']['bytes'] == types['field_state']['bytes'], 'symbol extents')
    return layout


def unchanged(command, original, state):
    require(len(command) == len(original) == 28 and
            owner.normalized(command) == owner.normalized(original), 'A2 launch differs')
    require(command[18:20] == ['-serial', 'file:' + str(state / 'uart-private.log')], 'UART path')
    require(command[22] == '-qmp' and re.fullmatch(
        r'tcp:127\.0\.0\.1:[1-9]\d{0,4},server=on,wait=off', command[23]), 'QMP endpoint')


def preflight(plan, worker=False):
    pins = plan['files']
    paths = {k: Path(row['path']).resolve() for k, row in pins.items()}
    app = paths['runner'].parents[2]
    build = app / 'build'
    sdk = build / 'sprite-visible512-qemu-mode0-01/sdk'
    old = build / 'sprite-visible512-timing-a2-01'
    state = build / 'sprite-visible512-spi-literal-01'
    out = BASE / '.build/spi-sprite-a2-literal-01'
    require(plan['source'] == SOURCE and Path(plan['output']).resolve() == out
            and Path(plan['state_output']).resolve() == state and not state.exists(), 'case outputs')
    require(out.is_dir() if worker else not out.exists(), 'fresh owner output')
    bounds = tuple(plan[x + '_seconds'] for x in ('controller', 'outer', 'bootstrap', 'capture', 'cleanup'))
    require(bounds == BOUNDS, 'time bounds')
    if worker:
        now = time.perf_counter()
        require(now < float(os.environ['SPI_RESET_BODY_DEADLINE']) <= now + 180, 'owner deadline')
    require(sys.flags.optimize == 0 and sys.flags.utf8_mode and sys.flags.dont_write_bytecode,
            'UTF-8, -B and active assertions required')
    expected = {
        **{k: app / p for k, p in IMPORTS.items()},
        'python': Path(sys.executable), 'adapter': Path(__file__),
        'typed': Path(spi.__file__), 'transport': Path(debug.__file__), 'owner': Path(owner.__file__),
        'tests': BASE / 'tools/test_spi_literal.py',
        'sdk': sdk.parent / 'SDK_QUALIFIED.json', 'negative': sdk.parent / 'SDK_TERMINAL.json',
        'ccdb': sdk / 'compile_commands.json', 'config': sdk / 'sdkconfig',
        'elf': sdk / 'powermanga_cyd2usb.elf', 'bin': sdk / 'powermanga_cyd2usb.bin',
        'manifest': sdk / 'package/manifest.json', 'flash': sdk / 'package/flash.bin',
        'original': build / 'sprite-visible512-timing-owner-01/RESULT.json',
        'report': old / 'REPORT.json', 'launch': old / 'LAUNCH.json', 'uart': old / 'uart-private.log',
        'sd': build / 'sprite-visible512-original-media-01/public-game-card.img',
    }
    require(set(paths) == set(expected) | {'qemu', 'receipt', 'master', 'lock', 'lcd', 'rom', 'app_rom'},
            'pin roles')
    require(all(paths[k] == p.resolve() for k, p in expected.items()), 'pin paths')
    for key, path in paths.items():
        require(owner.digest(path) == pins[key]['sha256'], 'changed pin ' + key)
        if key in SHA:
            require(pins[key]['sha256'] == SHA[key], 'wrong pin ' + key)

    def read(key):
        return json.loads(paths[key].read_bytes())

    receipt, sdk_info, terminal = read('receipt'), read('sdk'), read('original')
    arm, = [a for a in terminal['arms'] if a['label'] == 'a2']
    captured = receipt['captures']['a2']
    build_info = receipt['builds']['0']
    for role, sha in {
        'original': receipt['operators']['original_aba']['result_sha256'],
        'sdk': build_info['sdk_receipt_sha256'], 'negative': build_info['original_collector_sha256'],
        'bin': build_info['app_sha256'], 'config': build_info['sdkconfig_sha256'],
        'ccdb': sdk_info['artifacts']['compile_commands.json']['sha256'],
        **{k: captured[k + '_sha256'] for k in ('uart', 'report', 'launch')},
    }.items():
        require(pins[role]['sha256'] == sha, 'historical pin ' + role)
    require(sdk_info['source_commit'] == SOURCE == build_info['compiled_source']
            and sdk_info['sprite_mode'] == 0 and sdk_info['passed'] is True
            and sdk_info['original_owner_passed'] is False and sdk_info['inputs_unchanged'] is True
            and build_info['elf_sha256'] == SHA['elf'], 'qualified SDK selection')
    manifest = read('manifest')
    require(manifest['flash_sha256'] == SHA['flash']
            and manifest['sdk_spi_lock_snapshot']['generated_sha256'] == SHA['lock'], 'package')
    binary = paths['bin'].read_bytes()
    with paths['flash'].open('rb') as stream:
        stream.seek(65536)
        require(stream.read(len(binary)) == binary, 'app bytes in Flash')
    db = read('ccdb')
    for role, name in (('lock', 'spi_bus_lock.c'), ('master', 'spi_master.c'),
                       ('lcd', 'esp_lcd_panel_io_spi.c')):
        item, = [row for row in db if Path(row['file']).name == name]
        require(Path(item['file']).resolve() == paths[role], 'compile source ' + role)
    report = read('report')
    require(not terminal['passed'] and not arm['passed'] and arm['mode'] == 0
            and arm['actual_child_terminal'] == 1 and report['passed'] is False
            and report['exit_code'] == 0 and report['unchanged'] is True
            and report['inputs'] == {k: SHA[k] for k in ('flash', 'qemu', 'sd')}
            and captured['fatal_signature'] == SIGNATURE
            and len(report['windows']) == 1 and report['windows'][0]['label'] == 'initial-menu'
            and report['windows'][0]['valid'] is True, 'historical A2 negative')
    original = arm['argv']
    require(original == [str(paths['python']), '-X', 'utf8', '-B', str(paths['runner']),
            '--build', str(sdk), '--output', str(old), '--sd-image', str(paths['sd']),
            '--returned-menu', '--clock-mode', 'icount', '--icount-policy', 'serial-no-sleep',
            '--audio-mode', 'full'], 'original A2 observer arguments')
    args = original[5:]
    args[3] = str(state)
    require(args == plan['original_runner_args'], 'only fresh observer output may change')
    reference = read('launch')['argv']
    unchanged(reference, reference, old)
    rom = Path(reference[6])
    require(Path(reference[0]).resolve() == paths['qemu']
            and reference[8] == f'file={paths["flash"]},if=mtd,format=raw'
            and reference[11] == f'file={paths["sd"]},if=sd,format=raw'
            and reference[24:] == ['-accel', 'tcg,thread=single', '-icount', 'shift=3,align=off,sleep=off']
            and rom / 'esp32-v3-rom.bin' == paths['rom']
            and rom / 'esp32-v3-rom-app.bin' == paths['app_rom'], 'runtime operands')
    return out, check_elf(paths['elf'])


def registers(qmp, cpu):
    raw = qmp.execute('human-monitor-command', **{'command-line': 'info registers', 'cpu-index': cpu})
    # Keep only architectural state needed to identify the caller, not register dumps.
    keys = {'PC', 'A02', 'A04', 'A06', 'A08', 'A10', 'PS', 'INTENABLE', 'INTERRUPT', 'LITBASE'}
    values = {name: int(value, 16) for name, value in
              re.findall(r'\b(\w+)=([0-9a-fA-F]{8})\b', raw) if name in keys}
    require({'PC', 'A02', 'A04', 'A06', 'A08', 'A10'} <= values.keys(), 'missing Xtensa registers')
    return values


def stop_cpu(packet):
    m = re.fullmatch(r'T05thread:0?([12]);rwatch:0*400808d0;', packet)
    require(m, 'not the owned read watchpoint')
    return int(m[1]) - 1


def bind_host(regs, hosts):
    matches = [i for i, row in hosts.items() if row['address'] == regs['A02'] and row['address']]
    require(len(matches) == 1, 'ambiguous ISR host')
    index, = matches
    row = hosts[index]
    require(row['host']['id'] == index == row['lock']['host_id'], 'host/lock id mismatch')
    return {
        'peripheral': f'SPI{index+1}', 'compared_cs': regs['A08'],
        'stopped_memory_cs': row['host']['cur_cs'],
        'a10_matches_true_bg_entry': regs['A10'] == 1,
        'a6_matches_post_callback_device_index': regs['A06'] - regs['A02'] in range(0, 24, 4),
        'exact_preceding_interleaving_observed': False,
    }


def snapshot(qmp, layout, regs, cpu, result):
    read = spi.MemoryReader(qmp.execute)
    sym, types = layout['symbols'], layout['types']

    def word(name, index=0):
        return read.word(sym[name]['address'] + 4 * index)

    def fields(address, name):
        return read.fields(address, types[name], SCALARS[name])

    hosts = result['hosts'] = {}
    for index in (1, 2):
        address = word('bus_driver_ctx', index)
        row = hosts[index] = {'address': address}
        if address:
            host = row['host'] = fields(address, 'spi_host_t')
            lock = fields(host['bus_attr'], 'spi_bus_attr_t')['lock']
            row['lock_address'] = lock
            row['lock'] = fields(lock, 'spi_bus_lock_t')
    result['witness'] = bind_host(regs[cpu], hosts)
    tasks = result['tasks'] = {}
    for core in (0, 1):
        tcb = word('pxCurrentTCBs', core)
        offset = types['tskTaskControlBlock']['fields']['pcTaskName']['offset']
        name = read.read(tcb + offset, 16).split(b'\0', 1)[0]
        tasks[core] = {'tcb': tcb, 'name': name.decode('ascii', errors='replace')}
    result['field'] = fields(sym['field']['address'], 'field_state')
    active = word('active_transfer')
    result['transfer'] = fields(active, 'pm_lcd_transfer_t') if active else None
    result['spi_mmio'] = {hex(addr): debug.mmio_word(qmp, addr) for addr in sorted(debug.MMIO)}


class WatchTransport(debug.RSP):
    def send(self, command, deadline):
        require(command in {'?', 'Z' + WATCH, 'z' + WATCH, 'c', READ_CODE, READ_LITERAL},
                'undeclared RSP command')
        data = command.encode('ascii')
        remaining = deadline - time.perf_counter()
        require(remaining > 0, 'expired RSP send')
        self.socket.settimeout(min(2, remaining))
        self.socket.sendall(b'$' + data + b'#' + f'{sum(data) & 255:02x}'.encode())
        require(self.byte(deadline) == b'+', 'RSP request not acknowledged')


class LiteralBridge(debug.AssertBridge):
    def bootstrap(self, deadline):
        require(re.fullmatch(r'T05thread:0?[12];', self.rsp.exchange('?', deadline)), 'attach stop')
        require(self.rsp.exchange(READ_CODE, deadline).lower() == CODE.hex(), 'live ISR mismatch')
        require(self.rsp.exchange(READ_LITERAL, deadline).lower() == EXPR.to_bytes(4, 'little').hex(),
                'live literal mismatch')
        require(self.rsp.exchange('Z' + WATCH, deadline) == 'OK', 'read watchpoint unavailable')
        self.armed = self.meta['bootstrap_complete'] = True

    def start(self, qmp, deadline):
        require(self.armed and self.qmp is None, 'one armed watchpoint')
        self.qmp = qmp
        self.rsp.send('c', deadline)
        self.meta['guest_resumed'] = True
        self.thread = threading.Thread(target=self.watch, daemon=True, name='spi-literal-stop')
        self.thread.start()

    def handle_stop(self, packet):
        self.meta['stop_seen'] = True
        deadline = min(self.body_deadline, time.perf_counter() + 15)
        cpu = stop_cpu(packet)
        result = {'phase': 'read watchpoint, before assertion L32R', 'cpu': cpu}
        try:
            with self.qmp.bounded(deadline - 2):
                status = self.qmp.execute('query-status')
                require(status['status'] == 'debug' and status['running'] is False, 'not debug stopped')
                regs = result['registers'] = [registers(self.qmp, i) for i in (0, 1)]
                require(regs[cpu]['PC'] == PC and regs[cpu]['A08'] != 6, 'wrong PC or compared value')
                require(self.rsp.exchange(READ_CODE, deadline - 2).lower() == CODE.hex(), 'wrong code')
                self.meta['trigger_verified'] = True
                snapshot(self.qmp, self.layout, regs, cpu, result)
                self.meta['capture_qualified'] = True
        finally:
            # Even a partial typed read must not suppress the guest's own fatal.
            try:
                require(self.rsp.exchange('z' + WATCH, deadline) == 'OK', 'remove watchpoint')
                self.armed = False
                self.rsp.send('c', deadline)
                self.meta['resumed_after_owned_stop'] = True
            finally:
                owner.save(self.output / 'watch-stop-private.json', result)


def attach(qmp, process, out, layout, body):
    # Startup reads the segment during deobfuscation. Arm only at existing readiness.
    deadline = min(body, time.perf_counter() + 10)
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        endpoint = listener.getsockname()
    device = f'tcp:127.0.0.1:{endpoint[1]}'
    with qmp.bounded(deadline):
        reply = qmp.execute('human-monitor-command', **{'command-line': 'gdbserver ' + device})
        require(reply.strip() == f"Waiting for gdb connection on device '{device}'", 'local stub')
    sock = socket.create_connection(endpoint, timeout=min(2, max(.01, deadline-time.perf_counter())))
    bridge = LiteralBridge(WatchTransport(sock), process, out, layout, body)
    try:
        bridge.bootstrap(deadline)
        require(time.perf_counter() < deadline, 'bootstrap expired')
        bridge.start(qmp, deadline)
    except Exception:
        bridge.close()
        raise
    return bridge


def classify(code, report, meta):
    if meta.get('observer_error_type') or not meta.get('guest_resumed'):
        return 'instrumentation-incomplete'
    if meta['stop_seen']:
        if (meta['trigger_verified'] and meta['capture_qualified'] and meta.get('resumed_after_owned_stop')
                and meta.get('exact_fatal') and code == 1 and report.get('passed') is False):
            return 'qualified-watchpoint-original-failure'
        return 'incomplete-stop-or-fatal'
    if (code == 0 and report.get('passed') is True and report.get('exit_code') == 0
            and report.get('unchanged') is True and not meta.get('firmware_fatal_seen')
            and [w['label'] for w in report['windows'] if w['valid']] ==
            ['initial-menu', 'game', 'returned-menu']):
        return 'bounded-instrumented-non-reproduction'
    return 'controller-failed-without-qualified-stop'


def worker(plan, out, layout):
    pins = plan['files']
    state = Path(plan['state_output']).resolve()
    body = float(os.environ['SPI_RESET_BODY_DEADLINE'])
    reference = json.loads(Path(pins['launch']['path']).read_bytes())['argv']
    runner = Path(pins['runner']['path'])
    app = runner.parents[2]
    sys.path[:0] = [str(runner.parent), str(app / 'qemu'), str(app / 'tools')]
    spec = importlib.util.spec_from_file_location('a2_ordinary', runner)
    controller = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(controller)
    helper, runtime = controller.helper, controller.runtime
    popen, oracle, factory, argv = subprocess.Popen, helper.assert_engine_uart, runtime.QMP, sys.argv
    process = qmp = bridge = None
    fatal = attempted = False

    def launch(command, *args, **kwargs):
        nonlocal process
        require(process is None and time.perf_counter() < body, 'one bounded child')
        unchanged(command, reference, state)
        owner.save(out / 'actual-child-argv.json', command)
        process = popen(command, *args, **kwargs)
        owner.save(out / 'owned-qemu.json', {'pid': process.pid, 'observed_utc': owner.utc()})
        return process

    def connect(*args, **kwargs):
        nonlocal qmp
        require(qmp is None, 'one original QMP client')
        qmp = owner.SharedQMP(factory(*args, **kwargs))
        return qmp

    def observed(text):
        nonlocal fatal, attempted, bridge
        try:
            value = oracle(text)
        except RuntimeError:
            fatal = True
            raise
        if not attempted and 'Original engine ready:' in value:
            attempted = True
            bridge = attach(qmp, process, out, layout, body)
        if bridge:
            bridge.require_healthy()
        return value

    code, failure, cleanup = 1, None, None
    try:
        subprocess.Popen, helper.assert_engine_uart, runtime.QMP = launch, observed, connect
        sys.argv = [str(runner), *plan['original_runner_args']]
        code = controller.main()
    except Exception as error:
        failure = type(error).__name__
    finally:
        subprocess.Popen, helper.assert_engine_uart, runtime.QMP, sys.argv = popen, oracle, factory, argv
        if bridge:
            bridge.close()
        if process is not None and process.poll() is None:
            cleanup = 'forced'
            try:
                process.kill()
                process.wait(timeout=2)
            except (OSError, subprocess.SubprocessError) as error:
                cleanup = type(error).__name__
    report_file = state / 'REPORT.json'
    report = json.loads(report_file.read_bytes()) if report_file.exists() else {}
    meta = bridge.meta if bridge else {}
    uart = state / 'uart-private.log'
    exact = False
    if fatal and uart.is_file() and uart.stat().st_size <= 16 * 1024 * 1024:
        exact = ('assert failed: ' + SIGNATURE).encode() in uart.read_bytes()
    meta.update(firmware_fatal_seen=fatal, exact_fatal=exact, attach_attempted=attempted)
    status = classify(code, report, meta)
    same = all(owner.digest(p['path']) == p['sha256'] for p in pins.values())
    owner.save(out / 'worker-result.json', {
        'diagnostic_status': status, 'observer': meta, 'inputs_unchanged': same,
        'original_controller_exit': code, 'original_report': report, 'error_type': failure,
        'cleanup': cleanup, 'firmware_pass_claimed': False,
    })
    return 0 if (status == 'bounded-instrumented-non-reproduction' and same
                 and not failure and not cleanup) else 1


if __name__ == '__main__':
    # The reused owner's worker command passes -B but does not forward -X utf8.
    os.environ['PYTHONUTF8'] = '1'
    owner.preflight, owner.worker = preflight, worker
    raise SystemExit(owner.main(entrypoint=__file__))
