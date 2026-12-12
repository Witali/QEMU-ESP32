"""Pure Python contracts and fake-QMP fixtures; no compiler or live target."""
import json
import os
from pathlib import Path
import re
import sys
import tempfile
import unittest

sys.dont_write_bytecode=True
ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT));sys.path.insert(0,str(ROOT.parents[1]/'tools'))
import contract
import protocol
import prepare
import observe_spi_curcs as observe


def completed(case='A'):
    pair=contract.EXPECTED_CASES[case]
    return {'case_code':ord(case),'owner_core':pair['owner_core'],'expected_isr_core':pair['isr_core'],
            'owner_core_mask':1<<pair['owner_core'],'callback_core_mask':1<<pair['isr_core'],
            'submitted':4000,'callbacks':4000,'api_active':0,'api_overlaps':0,'canary_failures':0,
            'owner_failures':0,'isr_core_failures':0,'inflight_peak':2,
            'task_event_count':8004,'isr_event_count':4000,
            'setup_complete':1,'cleanup_complete':1,'done':1}


def spec(size, fields):
    return {'bytes':size,'fields':{name:{'offset':offset,'bytes':count} for name,offset,count in fields}}


class FakeQMP:
    def __init__(self):
        self.socket=self;self.commands=[];self.memory=bytearray(0x2000)
    def settimeout(self,value):pass
    def word(self,address,value):self.memory[address-0x3ff80000:address-0x3ff80000+4]=value.to_bytes(4,'little')
    def execute(self,name,**args):
        self.commands.append((name,args))
        if name=='stop':return {}
        if name=='query-status':return {'running':False,'status':'paused'}
        if name=='query-cpus-fast':return [{'cpu-index':0},{'cpu-index':1}]
        if name!='human-monitor-command':raise AssertionError('Unexpected command')
        command=args['command-line']
        if command.startswith('cpu '):return ''
        if command=='info registers':return 'PC=40080000'
        m=re.fullmatch(r'xp /(\d+)wx 0x([0-9a-f]+)',command)
        if not m:raise AssertionError('Unexpected HMP mutation')
        n=int(m[1]);address=int(m[2],16);start=address-0x3ff80000
        return f'0x{address:08x}: '+' '.join('0x'+int.from_bytes(self.memory[i:i+4],'little').to_bytes(4,'big').hex() for i in range(start,start+n*4,4))


def fixture_layout():
    names=list(completed())
    symbols={name:{'address':address,'bytes':size} for name,address,size in [
        ('bus_driver_ctx',0x3ff80000,12),('pxCurrentTCBs',0x3ff80010,8),
        ('spi_probe_state',0x3ff80600,len(names)*4),('spi_probe_task_events',0x3ff80700,1024),
        ('spi_probe_isr_events',0x3ff80b00,1024)]}
    types={'spi_host_t':spec(32,[('id',0,4),('cur_cs',4,4),('bus_attr',8,4),('device_acquiring_lock',12,4),('polling',16,1)]),
           'spi_bus_attr_t':spec(4,[('lock',0,4)]),
           'spi_bus_lock_t':spec(24,[('status',0,4),('acquiring_dev',4,4),('in_isr',8,1),('acq_dev_bg_active',9,1),('host_id',12,4)]),
           'tskTaskControlBlock':spec(32,[('pcTaskName',0,16)]),
           'spi_probe_state_t':spec(len(names)*4,[(name,i*4,4) for i,name in enumerate(names)])}
    return {'profile':'lcd-fixture','symbols':symbols,'types':types}


class ContractTests(unittest.TestCase):
    def test_fixed_matrix_and_budget(self):
        c=contract.load();self.assertEqual(c['cases'],contract.EXPECTED_CASES)
        self.assertEqual((c['draw_count'],c['host_deadline_seconds'],c['queue_depth']),(4000,120,3))
    def test_each_valid_case(self):
        for case in 'ABC':self.assertTrue(contract.check_done(completed(case),case))
    def test_case_d_is_not_admitted(self):
        with self.assertRaises(ValueError):contract.check_done(completed(),'D')
    def test_wrong_core_rejected(self):
        v=completed('B');v['callback_core_mask']=2
        with self.assertRaises(ValueError):contract.check_done(v,'B')
    def test_no_default_missing_counter(self):
        v=completed();del v['api_overlaps']
        with self.assertRaises(ValueError):contract.check_done(v,'A')
    def test_count_and_integrity_failures(self):
        for key in ('submitted','callbacks','api_overlaps','canary_failures','owner_failures','isr_core_failures','cleanup_complete'):
            v=completed();v[key]^=1
            with self.assertRaises(ValueError):contract.check_done(v,'A')
    def test_boolean_is_not_numeric_counter(self):
        v=completed();v['done']=True
        with self.assertRaises(ValueError):contract.check_done(v,'A')
    def test_pending_count_is_bounded(self):
        v=completed();v['inflight_peak']=3
        with self.assertRaises(ValueError):contract.check_done(v,'A')
    def test_fatal_after_terminal_never_passes(self):
        text='SPI_PROBE_DONE '+json.dumps(completed())+'\nassert failed: spi_intr\nRebooting...'
        with self.assertRaises(RuntimeError):protocol.done_record(text,'A')
    def test_duplicate_terminal_rejected(self):
        text=('SPI_PROBE_DONE '+json.dumps(completed())+'\n')*2
        with self.assertRaises(ValueError):protocol.done_record(text,'A')
    def test_valid_crlf_terminal(self):
        record=completed('C')
        self.assertEqual(protocol.done_record('SPI_PROBE_DONE '+json.dumps(record)+'\r\n','C'),record)
    def test_incomplete_terminal_is_not_acknowledged(self):
        self.assertIsNone(protocol.done_record('SPI_PROBE_DONE {','A'))
    def test_command_has_no_extra_storage_or_ui(self):
        cmd=protocol.command('qemu','rom','flash.bin','output',1234)
        self.assertEqual(cmd.count('-drive'),1);self.assertIn('-snapshot',cmd)
        self.assertEqual(cmd[cmd.index('-display')+1],'none')
        self.assertEqual(cmd[cmd.index('-nic')+1],'none')
        self.assertIn('none,id=probe_audio',cmd)
        self.assertNotIn('-gdb',cmd);self.assertNotIn('-semihosting',cmd)
    def test_fixture_profile_has_no_fake_game_symbols(self):
        symbols,types,_=observe.layout_contract('lcd-fixture')
        self.assertNotIn('field',symbols);self.assertNotIn('active_transfer',symbols)
        self.assertNotIn('field_state',types)
    def test_game_profile_remains_strict(self):
        layout=fixture_layout()
        with self.assertRaises(ValueError):observe.validate_layout('game',layout['symbols'],layout['types'])
        game_symbols,game_types,_=observe.layout_contract('game')
        self.assertTrue({'field','active_transfer'}<=game_symbols)
        self.assertTrue({'field_state','pm_lcd_transfer_t'}<=game_types)
    def test_missing_fixture_state_rejected(self):
        v=fixture_layout();del v['types']['spi_probe_state_t']['fields']['api_overlaps']
        with self.assertRaises(ValueError):observe.validate_layout('lcd-fixture',v['symbols'],v['types'])
    def test_unknown_profile_rejected(self):
        with self.assertRaises(ValueError):observe.layout_contract('optional-fields')
    def test_malformed_scalar_cannot_become_guessed_zero(self):
        v=fixture_layout();v['types']['spi_host_t']['fields']['cur_cs']['offset']=1000
        with self.assertRaises(ValueError):observe.validate_layout('lcd-fixture',v['symbols'],v['types'])
    def test_undeclared_ring_size_rejected(self):
        v=fixture_layout();v['symbols']['spi_probe_task_events']['bytes']=8192
        with self.assertRaises(ValueError):observe.validate_layout('lcd-fixture',v['symbols'],v['types'])
    def test_reset_phase_is_invalid_not_pre_fault(self):
        v=observe.uart_fault_phase('assert failed: spi_intr\nrst:0xc (SW_CPU_RESET)')
        self.assertEqual(v['fault_ownership_validity'],'invalid')
        self.assertFalse(v['exact_preceding_interleaving_observed'])
    def test_old_boot_marker_is_not_post_fault_reset(self):
        v=observe.uart_fault_phase('rst:0x1\nboot: ESP-IDF\nassert failed: spi_intr')
        self.assertEqual(v['fault_ownership_validity'],'unproven')
    def test_out_of_range_read_does_not_send_command(self):
        q=FakeQMP()
        with self.assertRaises(ValueError):observe.MemoryReader(q.execute).read(0x40000000,4)
        self.assertFalse(q.commands)
    def test_fake_qmp_captures_real_fixture_contract_only(self):
        layout=fixture_layout();observe.validate_layout('lcd-fixture',layout['symbols'],layout['types']);q=FakeQMP()
        q.word(0x3ff80004,0x3ff80100);q.word(0x3ff80100,1);q.word(0x3ff80104,6)
        q.word(0x3ff80108,0x3ff80200);q.word(0x3ff80200,0x3ff80300)
        q.word(0x3ff80010,0x3ff80400);q.word(0x3ff80014,0x3ff80500)
        with tempfile.TemporaryDirectory() as path:
            state=Path(path);(state/'uart.log').write_text('assert failed: spi_intr\nRebooting...')
            result=observe.capture(q,state,layout)
            self.assertTrue(result['capture_complete']);self.assertIn('fixture_state',result)
            self.assertNotIn('field',result);self.assertEqual(result['spi_hosts']['1']['host']['cur_cs'],6)
            self.assertEqual(result['uart_fault_phase']['fault_ownership_validity'],'invalid')
    def test_pinned_overlay_and_header_source_only(self):
        root=os.environ.get('SPI_FIXTURE_IDF_ROOT')
        if not root:self.skipTest('Pinned SDK path not supplied; no compiler required')
        source=Path(root)/'components/esp_hw_support/spi_bus_lock.c';before=source.read_bytes()
        with tempfile.TemporaryDirectory() as path:
            result=prepare.prepare(root,path)
            self.assertEqual(result['overlay_sha256'],prepare.GENERATED)
            self.assertIn('#define PROBE_DRAW_COUNT 4000',(Path(path)/'probe_config.h').read_text())
        self.assertEqual(source.read_bytes(),before)
    def test_patch_refuses_unpinned_source(self):
        with self.assertRaises(ValueError):prepare.overlay(b'not the frozen SDK')


if __name__=='__main__':unittest.main()
