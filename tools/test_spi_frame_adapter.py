"""Pure tests of the adapter boundary; no application, QMP server or compiler."""
from pathlib import Path
from types import SimpleNamespace
import json
import tempfile
import unittest
from unittest.mock import patch
import observe_spi_frame as adapter
from run_spi_frame_plan import case_passed, normalized_launch


class Socket:
    def __init__(self, timeout=5):self.timeout=timeout
    def gettimeout(self):return self.timeout
    def settimeout(self,value):self.timeout=value


class AdapterTests(unittest.TestCase):
    def fixture(self, main, predicate, timeout=5):
        qmp=SimpleNamespace(socket=Socket(timeout));calls=[]
        def factory(*args,**kwargs):calls.append((args,kwargs));return qmp
        runtime=SimpleNamespace(QMP=factory)
        helper=SimpleNamespace(assert_engine_uart=predicate,runtime=runtime)
        frame=SimpleNamespace(helper=helper,runtime=runtime)
        frame.main=lambda:main(frame)
        return frame,qmp,factory,calls
    def test_healthy_case_has_no_capture_or_extra_connection(self):
        def predicate(text):return text
        def main(frame):frame.runtime.QMP(123);self.assertEqual(frame.helper.assert_engine_uart('ok'),'ok');return 0
        frame,qmp,factory,calls=self.fixture(main,predicate)
        with tempfile.TemporaryDirectory() as temp,patch.object(adapter.spi,'capture') as capture:
            path=Path(temp);self.assertEqual(adapter.run_observed(frame,{},path,path/'uart-private.log'),0)
            capture.assert_not_called();self.assertEqual(len(calls),1)
        self.assertIs(frame.helper.assert_engine_uart,predicate);self.assertIs(frame.runtime.QMP,factory)
    def test_same_qmp_actual_uart_phase_and_original_error(self):
        fatal=RuntimeError('original predicate')
        def predicate(text):raise fatal
        def main(frame):frame.runtime.QMP(123);frame.helper.assert_engine_uart('fatal')
        frame,qmp,factory,calls=self.fixture(main,predicate);original_phase=adapter.spi.saved_uart_fault_phase
        with tempfile.TemporaryDirectory() as temp:
            state=Path(temp);uart=state/'uart-private.log';uart.write_text('assert failed: spi_intr\nRebooting...')
            def capture(actual,state,layout):
                self.assertIs(actual,qmp);actual.socket.settimeout(.01)
                phase=adapter.spi.saved_uart_fault_phase(state)
                self.assertEqual(phase['fault_ownership_validity'],'invalid')
                return {'capture_complete':True,'uart_fault_phase':phase}
            with patch.object(adapter.spi,'capture',capture),self.assertRaises(RuntimeError) as result:
                adapter.run_observed(frame,{},state,uart)
            self.assertIs(result.exception,fatal)
            meta=json.loads((state/'fatal-observer.json').read_text());self.assertTrue(meta['capture_completed'])
        self.assertEqual(qmp.socket.gettimeout(),5);self.assertIs(adapter.spi.saved_uart_fault_phase,original_phase)
        self.assertIs(frame.helper.assert_engine_uart,predicate);self.assertIs(frame.runtime.QMP,factory)
    def test_capture_failure_never_replaces_original_failure(self):
        fatal=RuntimeError('original predicate')
        def predicate(text):raise fatal
        def main(frame):frame.runtime.QMP(123);frame.helper.assert_engine_uart('fatal')
        frame,qmp,_,_=self.fixture(main,predicate,None)
        with tempfile.TemporaryDirectory() as temp:
            state=Path(temp)
            def capture(*args):qmp.socket.settimeout(.01);raise OSError('capture failed')
            with patch.object(adapter.spi,'capture',capture),self.assertRaises(RuntimeError) as result:
                adapter.run_observed(frame,{},state,state/'uart-private.log')
            self.assertIs(result.exception,fatal);self.assertIsNone(qmp.socket.gettimeout())
            meta=json.loads((state/'fatal-observer.json').read_text())
            self.assertEqual(meta['capture_error_type'],'OSError');self.assertFalse(meta['capture_completed'])
    def test_only_first_fatal_is_observed(self):
        def predicate(text):raise RuntimeError('original')
        def main(frame):
            frame.runtime.QMP(123)
            for _ in range(2):
                try:frame.helper.assert_engine_uart('fatal')
                except RuntimeError:pass
            return 1
        frame,_,_,_=self.fixture(main,predicate)
        with tempfile.TemporaryDirectory() as temp,patch.object(adapter.spi,'capture',return_value={'capture_complete':False}) as capture:
            path=Path(temp);self.assertEqual(adapter.run_observed(frame,{},path,path/'uart-private.log'),1)
            self.assertEqual(capture.call_count,1)
    def test_runtime_identity_is_required(self):
        frame,_,_,_=self.fixture(lambda f:0,lambda t:t);frame.helper.runtime=object()
        with self.assertRaises(ValueError):adapter.run_observed(frame,{},Path('.'),Path('unused'))
    def test_only_declared_audio_and_clock_modes(self):
        args=['--build','build','--output','output','--returned-menu','--audio-mode','music-off','--clock-mode','icount']
        self.assertEqual(adapter.check_args(args,Path('build/app.elf')),Path('output').resolve())
        for flag,value in [('--audio-mode','silent'),('--clock-mode','realtime')]:
            changed=list(args);changed[changed.index(flag)+1]=value
            with self.assertRaises(ValueError):adapter.check_args(changed,Path('build/app.elf'))
    def test_duplicate_flags_rejected(self):
        with self.assertRaises(ValueError):adapter.value(['--output','a','--output','b'],'--output')
    def test_zero_qemu_exit_does_not_waive_firmware_error(self):
        self.assertFalse(case_passed(0,{'passed':False,'error':'fatal','exit_code':0},True,True,False))
    def test_valid_components_do_not_waive_hash_or_launch_change(self):
        report={'passed':True,'error':None,'exit_code':0}
        self.assertTrue(case_passed(0,report,True,True,False))
        self.assertFalse(case_passed(0,report,False,True,False))
        self.assertFalse(case_passed(0,report,True,False,False))
    def test_normalization_preserves_sleep_and_model_flags(self):
        a={'argv':['qemu','-serial','file:a','-qmp','a','-icount','shift=3,sleep=on'],'clock_mode':'icount'}
        b={'argv':['qemu','-serial','file:b','-qmp','b','-icount','shift=3,sleep=on'],'clock_mode':'icount'}
        self.assertEqual(normalized_launch(a),normalized_launch(b))
        b['argv'][-1]='shift=3,sleep=off'
        self.assertNotEqual(normalized_launch(a),normalized_launch(b))


if __name__=='__main__':unittest.main()
