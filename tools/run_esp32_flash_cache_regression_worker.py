#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Finite firmware-free R1 controllers; requires exact product-bound review."""
import os
import sys

if not (sys.flags.isolated and sys.flags.no_site and sys.flags.no_user_site and
        sys.flags.dont_write_bytecode and sys.flags.optimize == 0):
    raise RuntimeError('Expected ordinary isolated no-site controller')
if os.environ.get('MSYSTEM') or getattr(sys, '_use_alt_sep', True):
    raise RuntimeError('Expected native controller startup')

import argparse
from contextlib import closing
import json
from pathlib import Path
import subprocess
from types import SimpleNamespace
import uuid


def need(value, message):
    if not value:
        raise RuntimeError(message)


def panel(xtensa, rom, out):
    import test_esp32_cyd_panel as p
    flash = out / 'synthetic-flash.bin'
    flash.write_bytes(b'\xff' * (4 * 1024 * 1024))
    base = [str(xtensa), '-L', str(rom), '-accel', 'qtest',
            '-drive', f'file={flash},if=mtd,format=raw,snapshot=on',
            '-display', 'none', '-audio', 'none', '-serial', 'none',
            '-monitor', 'none', '-nic', 'none', '-qtest', 'stdio',
            '-qtest-log', 'none', '-M']
    negative = [
        ('esp32,lcd-rotation=90', b'lcd-rotation requires st7789=on or ili9341=on'),
        ('esp32,st7789=on,lcd-rotation=45', b'lcd-rotation must be 0, 90, 180 or 270'),
        ('esp32,st7789-square=on', b'st7789-square requires st7789=on and modular=off'),
        ('esp32,ili9341=on,st7789=on', b'ili9341 requires st7789=off and modular=off'),
    ]
    for machine, diagnostic in negative:
        result = subprocess.run(base + [machine], input=b'', capture_output=True,
                                timeout=5, check=False)
        need(result.returncode == 1 and diagnostic in result.stderr,
             'Panel startup negative')

    class CheckedPanel(p.Panel):
        def spi(self, host, tx, select=None, command=None, address=None):
            need(0 < len(tx) <= 64, 'Panel SPI transaction bound')
            return super().spi(host, tx, select, command, address)

    rows = []
    for mode, machine in [('legacy', 'esp32,st7789=on'),
                          ('square', 'esp32,st7789=on,st7789-square=on'),
                          ('ili9341', 'esp32,ili9341=on')]:
        for rotation in (0, 90, 180, 270):
            option = machine + (f',lcd-rotation={rotation}' if rotation else '')
            folder = out / f'{mode}-{rotation}'
            folder.mkdir()
            port = p.port()
            name = 'r1-panel-' + uuid.uuid4().hex
            command = base + [option, '-name', name, '-qmp',
                              f'tcp:127.0.0.1:{port},server=on,wait=off']
            vm = None
            quit_ok = False
            try:
                vm = CheckedPanel(command, folder)
                vm.read(0x3ff4001c)
                with closing(p.QMP(port)) as qmp:
                    need(qmp.execute('query-name').get('name') == name,
                         'Panel QMP owner identity')
                    p.check(vm, qmp, mode, rotation)
                    qmp.execute('quit')
                    quit_ok = vm.proc.wait(timeout=3) == 0
                    need(quit_ok, 'Natural panel QMP exit')
            finally:
                if vm:
                    vm.close(expected_exit=quit_ok)
                    need(quit_ok and not vm.errors and vm.eof.is_set() and
                         not vm.cleanup_method and not vm.reader.is_alive() and
                         not vm.watcher.is_alive(), 'Panel transport/owner closure')
            rows.append(dict(mode=mode, rotation=rotation, qmp_quit=quit_ok))
    return dict(startup_negatives=4, panel_cases=rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--family', required=True,
                        choices=('clock', 'cpenable', 'cycles', 'panels',
                                 'rgb', 'riscv', 's3-mmu'))
    for name in ('source', 'xtensa', 'riscv', 'rom', 'out'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--guest-config', type=Path, required=True)
    parser.add_argument('--guest-limit', type=int, required=True)
    args = parser.parse_args()
    source = args.source.resolve(strict=True)
    xtensa, riscv, rom = (p.resolve(strict=True) for p in
                          (args.xtensa, args.riscv, args.rom))
    out = args.out.resolve()
    need(not out.exists(), 'Fresh controller output required')
    need(args.guest_limit > 0, 'Positive shared guest limit required')
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from run_esp32_flash_cache_regression import guest_count
    # The outer owner must bind complete source/tool/product namespaces first.
    sys.path.insert(0, str(source / 'tools'))
    actors = []
    original_popen = subprocess.Popen
    expected = dict(clock=2, cpenable=1, cycles=14, panels=16,
                    rgb=2, riscv=2, **{'s3-mmu': 1})[args.family]
    executable = riscv if args.family == 'riscv' else xtensa

    def observed_popen(*positional, **keywords):
        argv = positional[0] if positional else keywords.get('args')
        need(isinstance(argv, (list, tuple)) and argv and
             Path(argv[0]).resolve(strict=True) == executable,
             'Unreviewed controller executable')
        need(len(actors) < expected, 'Source-enumerated actor bound')
        limit = json.loads(args.guest_config.read_text())['QEMU_MAX_CONCURRENT']
        need(type(limit) is int and limit == args.guest_limit and
             guest_count() < limit, 'Fresh shared guest capacity refused')
        bound = list(argv)
        need('-nic' in bound and bound[bound.index('-nic') + 1] == 'none',
             'Controller requires the declared network-free launch')
        if '-audio' not in bound and '-audiodev' not in bound:
            bound += ['-audio', 'none']
        if positional:
            proc = original_popen(bound, *positional[1:], **keywords)
        else:
            keywords = dict(keywords, args=bound)
            proc = original_popen(**keywords)
        actors.append((proc, [str(v) for v in bound]))
        return proc

    subprocess.Popen = observed_popen
    data = {}
    try:
        if args.family in ('clock', 'cpenable', 's3-mmu'):
            module_name = dict(clock='test_esp32_clock_stall',
                               cpenable='test_esp32_cpenable_reset',
                               **{'s3-mmu': 'test_esp32s3_iommu_mttcg'})[args.family]
            module = __import__(module_name)
            sys.argv = [module.__file__, '--qemu', str(xtensa), '--out', str(out)]
            if args.family == 'clock':
                sys.argv += ['--rom-dir', str(rom)]
            elif args.family == 's3-mmu':
                sys.argv += ['--mmu-writer', 'guest', '--remaps', '64']
            need(module.main() == 0, 'Existing controller verdict')
            data = json.loads((out / 'report.json').read_text())
            need(data['passed'], 'Existing controller report')
        else:
            out.mkdir()
            if args.family == 'cycles':
                import test_esp32_cycles as c
                rows = []
                for mode in ('single', 'multi'):
                    parent = out / mode
                    parent.mkdir()
                    cases = [
                        ('normal', [c.stub(False), c.stub(True)], c.check_normal),
                        ('clock', [c.stub(False, 1400), c.stub(True)], c.check_clocks),
                        ('edges', [c.edges(), c.stub(True)], c.check_edges),
                        ('sleep', [c.sleep_irq(), c.stub(True)], c.check_sleep),
                        ('busy', [c.sleep_irq(True)] * 2, c.check_busy),
                        ('timers', [c.peripherals(), c.stub(True)], c.check_peripherals),
                        ('reset', [c.dependencies(), c.stub(True)], c.check_reset),
                    ]
                    for name, roms, check in cases:
                        result = c.run_case(xtensa, parent / name, mode, roms, check)
                        if name == 'busy':
                            need(result['paired'] > 0, 'IRQ interrupted paired work')
                        rows.append(dict(name=name, mode=mode, result=result))
                data = dict(cases=rows)
            elif args.family == 'panels':
                data = panel(xtensa, rom, out)
            elif args.family == 'rgb':
                from test_esp_rgb import check_display
                rows = check_display(xtensa, rom, out)
                need(len(rows) == 4, 'Four RGB machine/format cases')
                data = dict(cases=rows)
            elif args.family == 'riscv':
                import test_esp_riscv_irq_isa as r
                options = SimpleNamespace(qemu=riscv, stage='isa', no_icount=False)
                for machine in ('esp32c2', 'esp32c3'):
                    r.check(options, machine, out)
                data = dict(machines=['esp32c2', 'esp32c3'], phases_per_machine=2)
    finally:
        subprocess.Popen = original_popen
    need(len(actors) == expected, 'Exact source-enumerated actor count')
    terminals = [proc.poll() for proc, _ in actors]
    expected_terminals = [1] * 4 + [0] * 12 if args.family == 'panels' else [0] * expected
    need(terminals == expected_terminals, 'Actual natural actor terminals')
    report = dict(passed=True, family=args.family, data=data,
                  actors=[dict(pid=proc.pid, terminal=proc.returncode, argv=argv)
                          for proc, argv in actors])
    (out / 'worker-result.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(dict(passed=True, family=args.family, actors=len(actors))), flush=True)
    return 0


if __name__ == '__main__':
    sys.exit(main())
