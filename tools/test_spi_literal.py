#!/usr/bin/env python3
"""One host-only transaction. In-memory transport cases and the frozen A2 ELF."""
import argparse
from contextlib import nullcontext
import json
from pathlib import Path
import sys
import time
import unittest
from unittest.mock import patch

import observe_spi_literal as obs


class FakeQMP:
    def __init__(self):
        self.seen = []

    def bounded(self, deadline):
        return nullcontext()

    def execute(self, name, **args):
        if name == 'query-status':
            return {'running': False, 'status': 'debug'}
        if name != 'human-monitor-command' or args.get('command-line') != 'info registers':
            raise AssertionError('unexpected QMP command')
        cpu = args['cpu-index']
        self.seen.append(cpu)
        pc = obs.PC if cpu == 1 else 0x40086fe3
        return f'PC={pc:08x}\n A02=3ffb2000 A04=00000008 A06=00000001 A08=00000000 A10=00000001'


class FakeRSP:
    def __init__(self):
        self.calls = []

    def exchange(self, command, deadline):
        self.calls.append(command)
        return {'?': 'T05thread:01;', obs.READ_CODE: obs.CODE.hex(),
                obs.READ_LITERAL: '2ca6403f', 'Z3,400808d0,4': 'OK',
                'z3,400808d0,4': 'OK'}[command]

    def send(self, command, deadline):
        self.calls.append(command)


class Contracts(unittest.TestCase):
    def setUp(self):
        self.bridge = obs.LiteralBridge(FakeRSP(), None, Path('unused'), {}, time.perf_counter() + 180)
        self.bridge.qmp = FakeQMP()
        self.packet = 'T05thread:02;rwatch:00000000400808d0;'

    def test_bootstrap(self):
        self.bridge.bootstrap(time.perf_counter() + 10)
        self.assertEqual(self.bridge.rsp.calls, ['?', 'm400841ac,15', 'm400808d0,4', 'Z3,400808d0,4'])

    def test_reject_wrong_stops(self):
        for packet in ('S05', 'T05thread:03;rwatch:400808d0;', 'T05thread:01;watch:400808d0;',
                       'T05thread:02;rwatch:400808d4;', 'T05thread:01;'):
            with self.assertRaises(ValueError):
                obs.stop_cpu(packet)
        self.assertEqual(obs.stop_cpu(self.packet), 1)
        self.assertEqual(obs.stop_cpu('T05thread:01;rwatch:400808d0;'), 0)

    def test_no_writes_steps_or_execution_breaks(self):
        for command in ('s', 'Z1,400841be,3', 'M400808d0,4:00000000', 'P01=00', 'm0,1000'):
            with self.assertRaises(ValueError):
                obs.WatchTransport(None).send(command, time.perf_counter() + 1)

    def test_exact_stop_and_resume(self):
        with patch.object(obs, 'snapshot') as capture, patch.object(obs.owner, 'save'):
            self.bridge.handle_stop(self.packet)
            self.assertEqual(capture.call_count, 1)
        self.assertEqual(self.bridge.qmp.seen, [0, 1])
        self.assertTrue(self.bridge.meta['capture_qualified'])
        self.assertEqual(self.bridge.rsp.calls[-2:], ['z3,400808d0,4', 'c'])

    def test_wrong_cpu_not_qualified(self):
        with patch.object(obs.owner, 'save'), self.assertRaises(ValueError):
            self.bridge.handle_stop('T05thread:01;rwatch:400808d0;')
        self.assertFalse(self.bridge.meta['trigger_verified'])
        self.assertEqual(self.bridge.rsp.calls, ['z3,400808d0,4', 'c'])

    def test_incomplete_reads_still_resume(self):
        with patch.object(obs.owner, 'save'), patch.object(obs, 'snapshot', side_effect=TimeoutError), \
                self.assertRaises(TimeoutError):
            self.bridge.handle_stop(self.packet)
        self.assertTrue(self.bridge.meta['trigger_verified'])
        self.assertFalse(self.bridge.meta['capture_qualified'])
        self.assertEqual(self.bridge.rsp.calls[-2:], ['z3,400808d0,4', 'c'])

    def test_host_binding_and_distinct_memory_sample(self):
        regs = obs.registers(FakeQMP(), 1)
        hosts = {i: {'address': 0x3ffb0000 + i * 4096, 'host': {'id': i, 'cur_cs': 6},
                     'lock': {'host_id': i}} for i in (1, 2)}
        witness = obs.bind_host(regs, hosts)
        self.assertEqual(witness['peripheral'], 'SPI3')
        self.assertEqual((witness['compared_cs'], witness['stopped_memory_cs']), (0, 6))
        self.assertFalse(witness['exact_preceding_interleaving_observed'])
        hosts[2]['lock']['host_id'] = 1
        with self.assertRaises(ValueError):
            obs.bind_host(regs, hosts)
        hosts[1]['address'] = hosts[2]['address']
        with self.assertRaises(ValueError):
            obs.bind_host(regs, hosts)

    def test_original_failure_and_non_reproduction(self):
        meta = self.bridge.meta
        meta.update(guest_resumed=True)
        report = {'passed': True, 'exit_code': 0, 'unchanged': True,
                  'windows': [{'label': k, 'valid': True} for k in ('initial-menu', 'game', 'returned-menu')]}
        self.assertEqual(obs.classify(0, report, meta), 'bounded-instrumented-non-reproduction')
        report['windows'].pop()
        self.assertNotEqual(obs.classify(0, report, meta), 'bounded-instrumented-non-reproduction')
        meta.update(stop_seen=True, trigger_verified=True, capture_qualified=True,
                    resumed_after_owned_stop=True, exact_fatal=True)
        report['passed'] = False
        self.assertEqual(obs.classify(1, report, meta), 'qualified-watchpoint-original-failure')
        self.assertNotEqual(obs.classify(0, report, meta), 'qualified-watchpoint-original-failure')

    def test_launch_preservation(self):
        ref = json.loads(Path(PLAN['files']['launch']['path']).read_bytes())['argv']
        state = Path(PLAN['state_output'])
        argv = list(ref)
        argv[19] = 'file:' + str(state / 'uart-private.log')
        argv[23] = 'tcp:127.0.0.1:23456,server=on,wait=off'
        obs.unchanged(argv, ref, state)
        for i in range(28):
            bad = list(argv)
            bad[i] += '-changed'
            with self.assertRaises(ValueError):
                obs.unchanged(bad, ref, state)

    def test_frozen_case(self):
        out, layout = obs.preflight(PLAN)
        self.assertFalse(out.exists())
        self.assertEqual(layout['elf_sha256'], obs.SHA['elf'])
        self.assertEqual(layout['types']['spi_host_t']['fields']['cur_cs']['offset'], 100)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--plan', type=Path, required=True)
    args = parser.parse_args()
    PLAN = json.loads(args.plan.read_bytes())
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(Contracts)
    result = unittest.TextTestRunner(verbosity=2, failfast=True).run(suite)
    print(json.dumps({'count': result.testsRun, 'passed': result.wasSuccessful(),
                      'plan_sha256': obs.owner.digest(args.plan), 'pins': len(PLAN['files']),
                      'guest_started': False}), flush=True)
    sys.exit(0 if result.wasSuccessful() else 1)
