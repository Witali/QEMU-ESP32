"""One explicitly selected fixture case, fresh process, fixed 120-host-second cap."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import time

sys.dont_write_bytecode=True
from contract import ROOT, check_done, load
from prepare import GENERATED
from protocol import command, done_record, FATAL, QEMU_SHA
TASK=ROOT.parents[1]
sys.path.insert(0,str(TASK/'tools'))
import observe_spi_curcs as observe


class QMP:
    def __init__(self,port,deadline):
        self.deadline=deadline
        remaining=deadline-time.monotonic()
        if remaining<=0:raise TimeoutError('Case active deadline')
        self.socket=socket.create_connection(('127.0.0.1',port),timeout=min(2,remaining))
        self.stream=self.socket.makefile('rwb')
        try:
            if not self.stream.readline():raise EOFError('QMP greeting closed')
            self.execute('qmp_capabilities')
        except BaseException:
            self.close();raise
    def execute(self,name,**arguments):
        remaining=self.deadline-time.monotonic()
        if remaining<=0:raise TimeoutError('Case active deadline')
        self.socket.settimeout(min(2,remaining))
        self.stream.write((json.dumps({'execute':name,'arguments':arguments})+'\n').encode());self.stream.flush()
        while True:
            line=self.stream.readline()
            if not line:raise EOFError('QMP closed')
            result=json.loads(line)
            if 'error' in result:raise RuntimeError('QMP command failed')
            if 'return' in result:return result['return']
    def close(self):
        try:self.stream.close()
        finally:self.socket.close()


def sha(path):return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--case',choices=('A','B','C'),required=True)
    p.add_argument('--observer-profile',choices=('lcd-fixture',),default='lcd-fixture')
    p.add_argument('--package',type=Path,required=True);p.add_argument('--qemu',type=Path,required=True)
    p.add_argument('--qemu-root',type=Path,default=Path('C:/Work/QEMU-ESP32'))
    p.add_argument('--output',type=Path,required=True);p.add_argument('--execute',action='store_true')
    a=p.parse_args();c=load();package=a.package.resolve();output=a.output.resolve()
    if output.exists() or not output.is_relative_to(TASK/'.build'):raise ValueError('Fresh local .build output required')
    manifest=json.loads((package/'manifest.json').read_text())
    if manifest['profile']!='lcd-fixture' or manifest['overlay_sha256']!=GENERATED:raise ValueError('Fixture provenance mismatch')
    if sha(a.qemu)!=QEMU_SHA or sha(package/'flash.bin')!=manifest['flash_sha256'] or sha(package/'fixture.elf')!=manifest['elf_sha256']:
        raise ValueError('Pinned executable/image/ELF mismatch')
    if sha(ROOT/'transport.json')!=manifest['transport_sha256']:raise ValueError('Transport changed since build')
    layout=observe.elf_layout(package/'fixture.elf',a.observer_profile)
    inputs={str(path):sha(path) for path in [a.qemu,package/'flash.bin',package/'fixture.elf',package/'manifest.json',
            ROOT/'transport.json',ROOT/'contract.py',ROOT/'protocol.py',Path(__file__),TASK/'tools/observe_spi_curcs.py']}
    if not a.execute:
        print(json.dumps({'prepared_only':True,'case':a.case,'deadline_seconds':120,'inputs':len(inputs)}));return 0
    output.mkdir(parents=True);started=time.monotonic()
    # Reserve five of the declared 120 host seconds for forced owned cleanup.
    deadline=started+c['host_deadline_seconds']-5
    with socket.socket() as listener:listener.bind(('127.0.0.1',0));port=listener.getsockname()[1]
    argv=command(a.qemu,a.qemu_root/'share/qemu',package/'flash.bin',output,port)
    (output/'command.json').write_text(json.dumps(argv,indent=2)+'\n')
    (output/'input-pins.json').write_text(json.dumps(inputs,indent=2)+'\n')
    (output/'elf-layout.json').write_text(json.dumps(layout,indent=2)+'\n')
    env=os.environ.copy();env['PATH']=str(a.qemu_root/'bin')+os.pathsep+env['PATH']
    process=None;qmp=None;result={'case':a.case,'passed':False,'scope':'Finite fixture only; no game/physical/timing admission'}
    try:
        with (output/'qemu.log').open('wb') as log:
            process=subprocess.Popen(argv,stdout=log,stderr=log,env=env,creationflags=subprocess.CREATE_NO_WINDOW)
        (output/'owned-qemu.json').write_text(json.dumps({'pid':process.pid})+'\n')
        selected=False
        while time.monotonic()<deadline:
            if process.poll() is not None:raise RuntimeError('QEMU exited before terminal')
            if qmp is None:
                try:qmp=QMP(port,deadline)
                except OSError:time.sleep(.05);continue
            uart=output/'uart.log'
            if uart.exists() and uart.stat().st_size>16*1024*1024:raise RuntimeError('UART exceeds fixed bound')
            text=uart.read_text(errors='replace') if uart.exists() else ''
            if FATAL.search(text):
                try:result['capture_complete']=observe.capture(qmp,output,layout)['capture_complete']
                except Exception as error:result['capture_error_type']=type(error).__name__
                raise RuntimeError('Fixture fatal; original failure retained')
            if not selected and 'SPI_PROBE_SELECT A/B/C count=4000' in text:
                qmp.execute('send-key',keys=[{'type':'qcode','data':a.case.lower()}],**{'hold-time':1});selected=True
            record=done_record(text,a.case)
            if record:
                if not selected:raise RuntimeError('Terminal before owned case selection')
                qmp.execute('stop')
                if qmp.execute('query-status')['running']:raise RuntimeError('Terminal stop failed')
                spec=layout['types']['spi_probe_state_t'];address=layout['symbols']['spi_probe_state']['address']
                observed=observe.MemoryReader(qmp.execute).fields(address,spec,list(spec['fields']))
                check_done(observed,a.case)
                if any(observed[k]!=v for k,v in record.items()):raise RuntimeError('UART/QMP final counters differ')
                result['final_state']=observed;result['terminal_scope']='normal finite completion, not a fault snapshot'
                try:qmp.execute('quit')
                except (EOFError,ConnectionResetError,BrokenPipeError):result['qmp_quit_closed']=True
                process.wait(timeout=max(.01,min(5,deadline-time.monotonic())))
                if process.returncode!=0:raise RuntimeError('Nonzero completed QEMU exit')
                result['passed']=True;break
            time.sleep(.05)
        else:raise TimeoutError('Active deadline; five seconds reserved for cleanup')
    except Exception as error:
        result['error_type']=type(error).__name__
    finally:
        if process and process.poll() is None:
            try:process.terminate();process.wait(timeout=5)
            except (OSError,subprocess.TimeoutExpired) as error:result['cleanup_error_type']=type(error).__name__
        if qmp:
            try:qmp.close()
            except (OSError,ValueError):pass
        result['exit_code']=process.returncode if process else None
        result['owned_process_stopped']=process is None or process.poll() is not None
        result['host_seconds']=time.monotonic()-started
        result['inputs_unchanged']=all(sha(path)==value for path,value in inputs.items())
        result['passed']=result['passed'] and result['inputs_unchanged'] and result['owned_process_stopped']
        (output/'report.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:result[k] for k in ('case','passed','exit_code','owned_process_stopped','inputs_unchanged')}))
    return 0 if result['passed'] else 1


if __name__=='__main__':raise SystemExit(main())
