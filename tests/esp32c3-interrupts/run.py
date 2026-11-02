#!/usr/bin/env python3
"""Run the same bare-metal IRQ cases before and after a real system reset."""
from pathlib import Path
import argparse, hashlib, json, os, subprocess, tempfile, time
root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--qemu',required=True,type=Path)
p.add_argument('--guest',type=Path,default=root/'.cache/irq-validation.elf')
p.add_argument('--report',type=Path,default=root/'.cache/irq-validation.json')
a=p.parse_args()
expected={'higher_priority_before_lower_id','equal_priority_lowest_id_first',
 'threshold_defers_asserted_level','priority_zero_always_masked',
 'priority_register_and_irq31','pending_priority_reconfiguration','pending_status_register'}
cache=(root/'.cache/irq-test-runs').resolve();assert cache.is_relative_to(root.resolve())
cache.mkdir(parents=True,exist_ok=True)
with tempfile.TemporaryDirectory(prefix='case-',dir=cache) as temporary:
 work=Path(temporary).resolve();assert work.parent==cache
 uart=work/'uart.log'
 cmd=[str(a.qemu),'-M','esp32c3,default-peripherals=off','-accel','tcg,thread=single',
  '-icount','shift=10,align=off,sleep=off','-display','none','-monitor','stdio',
  '-serial','file:'+uart.as_posix(),'-nic','none','-kernel',str(a.guest)]
 child=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
 reset=False;started=time.monotonic();lines=[]
 try:
  while time.monotonic()-started<12:
   if uart.exists():lines=uart.read_text(errors='replace').splitlines()
   if any(line=='IRQ_MATRIX_FAIL' for line in lines):break
   passes=sum(line=='IRQ_MATRIX_PASS' for line in lines)
   if passes and not reset:
    child.stdin.write(b'system_reset\n');child.stdin.flush();reset=True
   if passes>=2 or child.poll() is not None:break
   time.sleep(0.02)
 finally:
  if child.poll() is None:child.kill()
  child.communicate()
 selected=[line for line in lines if line.startswith('IRQ_')]
 phases=[];phase=[]
 for line in selected:
  if line.startswith('IRQ_CASE_'):phase.append(line)
  if line.startswith('IRQ_MATRIX_'):phases.append(phase);phase=[]
 passed=reset and len(phases)==2 and all(
  len(phase)==len(expected) and
  {line.removeprefix('IRQ_CASE_PASS ') for line in phase}==expected
  for phase in phases)
 result={'passed':passed,'hardwareReset':reset,'phases':phases,
  'guestSha256':hashlib.sha256(a.guest.read_bytes()).hexdigest(),
  'qemuSha256':hashlib.sha256(a.qemu.read_bytes()).hexdigest(),
  'elapsedSeconds':time.monotonic()-started}
 a.report.parent.mkdir(parents=True,exist_ok=True)
 a.report.write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
 print(json.dumps(result,indent=2))
 raise SystemExit(0 if passed else 1)
