#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Decode local ESP8266 diagnostic UART into an explicit new output file.

No serial access, uploads or firmware execution. Register records may be
private device data; only counts are printed. Initial boot-prefix recovery
is an explicit saved-data option, never a rewrite of a prior strict result.
The complete field means marker presence, not SDK or connection acceptance.
"""
import argparse
import json
from pathlib import Path
import re

MAX_UART_BYTES = 262144
MAX_RECORDS = 48
MAX_INITIAL_BOOT_PREFIX_BYTES = 4096

PHASES={'app_enter','before_nvs','after_nvs','before_event_loop','after_event_loop',
 'before_wifi_init','after_wifi_init','ram_storage','before_set_mode','after_set_mode',
 'before_set_config','after_set_config','before_wifi_start','after_wifi_start',
 'event_sta_start','event_disconnected','event_got_ip','wait_return','wifi_stop','wifi_deinit'}
BASE=re.compile(rb'ESP8266_DIAG seq=(\d+) phase=([a-z_]+) rc=(-?\d+) rtc710=([0-9a-f]{8}) rf5e8=([0-9a-f]{8}) cpu=([0-9a-f]{8}) cnt0=([0-9a-f]{8}) cnt1=([0-9a-f]{8})')
RF=re.compile(rb'ESP8266_DIAG_RF seq=(\d+) phase=([a-z_]+) rf5a0=([0-9a-f]{8})')
def need(ok,message):
    if not ok:raise RuntimeError(message)
def decode(raw):
    need(type(raw) is bytes and len(raw)<=MAX_UART_BYTES,'UART byte bound')
    records={};rf={};complete=0
    for line in raw.split(b'\n')[:-1]:
        line=line.rstrip(b'\r')
        if line==b'ESP8266_DIAG_COMPLETE':complete+=1;continue
        if not line.startswith(b'ESP8266_DIAG'):continue
        match=BASE.fullmatch(line)
        if match:
            seq=int(match[1]);phase=match[2].decode();status=int(match[3])
            need(0<=seq<MAX_RECORDS and seq not in records and phase in PHASES and -(1<<31)<=status<(1<<31),'Checkpoint identity/type bound')
            records[seq]=dict(sequence=seq,phase=phase,status=status,rtc710=int(match[4],16),
                rf5e8=int(match[5],16),cpuSelector=int(match[6],16),counterBefore=int(match[7],16),counterAfter=int(match[8],16))
            continue
        match=RF.fullmatch(line)
        need(match is not None,'Malformed diagnostic UART line')
        seq=int(match[1]);phase=match[2].decode()
        need(seq not in rf and 0<=seq<MAX_RECORDS and phase in PHASES,'RF record identity')
        rf[seq]=(phase,int(match[3],16))
    need(complete<=1 and len(records)<=MAX_RECORDS,'Completion/record bound')
    for seq,(phase,value) in rf.items():
        need(seq in records and records[seq]['phase']==phase,'RF record join')
        records[seq]['rf5a0']=value
    return dict(records=[records[k] for k in sorted(records)],complete=complete==1,
                measurement='Non-atomic firmware samples; UART output perturbs execution')

# Offline recovery concerns exactly one intact initial record, not later noise.
PREFIX=b'ESP8266_DIAG seq=0 '
PATTERN=re.compile(rb'ESP8266_DIAG seq=0 phase=app_enter rc=0 rtc710=[0-9a-f]{8} rf5e8=[0-9a-f]{8} cpu=[0-9a-f]{8} cnt0=[0-9a-f]{8} cnt1=[0-9a-f]{8}')
def normalize(raw):
    if type(raw) is not bytes or len(raw)>MAX_UART_BYTES:raise RuntimeError('Raw UART bound')
    lines=raw.split(b'\n')
    if len(lines)<2 or raw.count(PREFIX)!=1:raise RuntimeError('Exactly one initial frame required')
    first=lines[0].rstrip(b'\r');at=first.find(PREFIX)
    if not 0<=at<=MAX_INITIAL_BOOT_PREFIX_BYTES or b'ESP8266_DIAG' in first[:at] or not PATTERN.fullmatch(first[at:]):
        raise RuntimeError('Only intact first app-enter record may be resynchronized')
    normalized=first[at:]+b'\n'+b'\n'.join(lines[1:])
    return normalized,at


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--uart',type=Path,required=True)
    parser.add_argument('--out',type=Path,required=True)
    parser.add_argument('--recover-initial-boot-prefix',action='store_true')
    args=parser.parse_args()
    raw=args.uart.read_bytes()
    prefix=0
    if args.recover_initial_boot_prefix:
        raw,prefix=normalize(raw)
    result=decode(raw)
    result['initialBootPrefixRecovered']=args.recover_initial_boot_prefix
    result['initialBootPrefixBytes']=prefix
    with args.out.open('x',encoding='utf-8') as stream:
        json.dump(result,stream,indent=2);stream.write('\n')
    print(json.dumps(dict(records=len(result['records']),complete=result['complete'],
                         initialBootPrefixRecovered=args.recover_initial_boot_prefix,
                         rawRegisterValuesPrinted=False)))

if __name__=='__main__':main()
