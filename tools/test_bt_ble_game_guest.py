#!/usr/bin/env python3
"""One normal-ROM full-game/menu HIDS input witness, public fixture only.

The named guest uses genuine NimBLE/store/decoder/game paths. No first-pair,
radio, cipher, real input, legacy keyboard injection or physical operation.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import socket
import subprocess
import threading
import time
import uuid

from test_bt_keyboard_chardev import QMP, sha
from test_esp32_idf6_compat import need

# Basenames from the immutable SDK03 original-engine source manifest. The
# real LOG_ERR macro supplies __FILE__, __LINE__ and __func__; never retain
# its arbitrary format string, arguments or source directory.
ORIGINAL_MODULES = frozenset('''
bonus.c config_file.c congratulations.c counter_shareware.c curve_phase.c
display.c display_sdl.c display_sdl2.c display_x11.c electrical_shock.c
enemies.c energy_gauge.c explosions.c extra_gun.c gfx_wrapper.c gfxroutines.c
grid_phase.c guardians.c images.c inits_game.c lispreader.c log_recorder.c
lonely_foes.c main.c menu.c menu_sections.c meteors_phase.c movie.c options_panel.c
powermanga.c satellite_protections.c scale2x.c scale3x.c scalebit.c script_page.c
scrolltext.c sdl_mixer.c shockwave.c shots.c spaceship.c spaceship_weapons.c
special_keys.c sprites_string.c starfield.c text_overlay.c texts.c tools.c
'''.split())


def original_error_identity(text):
    match = re.match(r'^original ([^\r\n]{1,512}?\.c):(\d{1,6}) '
                     r'([A-Za-z_][A-Za-z0-9_]{0,79}):', text)
    if not match:
        return None
    basename = re.split(r'[\\/]', match[1])[-1]
    if basename not in ORIGINAL_MODULES or int(match[2]) == 0:
        return None
    return dict(file=basename, line=int(match[2]), function=match[3])


def public_line(raw):
    text = re.sub(r'\x1b\[[0-9;]*m', '', raw.decode('ascii', errors='replace')).strip()
    original = original_error_identity(text)
    if original:
        return ('BLE-GAME originalError=1 file={file} line={line} function={function}\n'
                .format(**original).encode('ascii'))
    if re.search(r'(?<!\S)Original engine stopped$', text):
        return b'BLE-GAME engineStopped=1\n'
    patterns = (
        r'PMBT READY v=1 commands=@BT_HELP',
        r'PMBT DIAG_STORE v=1 result=-?\d+',
        r'PMBT STATUS v=1 phase=\d+ error=\d+ adapter=[0-9A-F]{8} pairing=\d+ peers=\d+',
        r'PMBT LIST v=1 gen=\d+ count=\d+ selected=\d+ dropped=\d+',
        r'PMBT END gen=\d+',
        r'PMBT QUEUED ok=[01]',
        r'PMBT RESULT action=\d+ ok=[01]',
        r'PMBT RESULT ok=0 reason=(?:STALE_VIEW|STALE_LIST)',
        r'PMBT ERROR reason=(?:SYNTAX|GAME_BUSY|LIST_REQUIRED|STALE_LIST|SCANNING|LIST_CHANGED)',
        r'PMBT GAME_HANDOFF v=1 external_hci=1',
        r'PMBT HEAP_FAIL v=1 requested=\d{1,10} caps=6144 free_after=\d{1,10} largest_after=\d{1,10} snapshot=after_return',
        r'PMBT GAME v=1 ready=[01] query=\d+ polls=\d+ active=[01] active_polls=\d+ press=\d+ release=\d+ text_events=\d+ ticks=\d+ movie=[01] menu=-?\d+ section=-?\d+ ship_x=-?\d+ ship_y=-?\d+',
        r'PM_BLE: (?:connect_status|disconnect_reason)=-?\d+',
        r'PM_BLE: security_status=-?\d+ lookup=-?\d+ encrypted=[01] authenticated=[01] bonded=[01] key_bytes=\d+ compatible=[01]',
    )
    for pattern in patterns:
        match = re.search(r'(?<!\S)' + pattern + r'$', text)
        if match:
            return (match[0] + '\n').encode('ascii')
    device = re.search(r'(?<!\S)(PMBT DEVICE gen=\d+ id=\d+ transport=BLE kind=(?:HID|INFO) rssi_valid=[01] rssi=-?\d+) name="[^\r\n]*"$', text)
    if device:
        return (device[1] + '\n').encode('ascii')
    return None


def stop_evidence(text):
    """Caller supplies only complete console bytes after its Enter epoch."""
    errors, stopped = [], False
    for line in re.findall(r'^[^\r\n]*\r?\n', text, re.MULTILINE):
        normalized = re.sub(r'\x1b\[[0-9;]*m', '', line).strip()
        original = original_error_identity(normalized)
        if original and len(errors) < 16:
            errors.append(original)
        stopped |= public_line(line.encode('ascii',errors='replace')) == b'BLE-GAME engineStopped=1\n'
    return dict(originalErrors=errors,engineStopped=True) if errors and stopped else None


def heap_failure_evidence(text):
    """Only complete numeric receipts in the caller's post-Enter epoch."""
    stopped = stop_evidence(text)
    if not stopped:
        return None
    rows = []
    for line in re.findall(r'^[^\r\n]*\r?\n', text, re.MULTILINE):
        safe = public_line(line.encode('ascii', errors='replace'))
        if safe is None or not safe.startswith(b'PMBT HEAP_FAIL '):
            continue
        fields = {key: int(value) for key, value in re.findall(
            r'(requested|caps|free_after|largest_after)=(\d+)', safe.decode('ascii'))}
        if (set(fields) != {'requested', 'caps', 'free_after', 'largest_after'} or
                not 0 < fields['requested'] <= 0xffffffff or
                fields['caps'] != 6144 or
                not 0 <= fields['largest_after'] <= fields['free_after'] <= 0xffffffff):
            continue
        rows.append(fields)
        if len(rows) == 16:
            break
    return dict(**stopped, heapFailures=rows) if rows else None


def gameplay_row(row):
    return (row.get('ready') == 1 and row.get('movie') == 0 and
            row.get('menu') == 0 and row.get('section') == 0 and
            row.get('ticks', 0) > 0 and row.get('polls', 0) > 0)


def gameplay_moved_right(row, baseline):
    return (gameplay_row(row) and row['ship_x'] > baseline['ship_x'] and
            row['ticks'] > baseline['ticks'])


class Console:
    def __init__(self, process, path, deadline):
        need(process.stdin is not None and process.stdout is not None, 'Owned anonymous console pipes')
        self.process, self.path, self.deadline = process, path, deadline
        self.lock, self.eof = threading.Lock(), threading.Event()
        self.data, self.failure = bytearray(), None
        self.received = self.omitted = self.public = self.query = 0
        self.original_errors, self.engine_stopped = [], False
        self.thread = threading.Thread(target=self.reader, daemon=True)
        self.thread.start()

    def reader(self):
        pending = bytearray()
        try:
            with self.path.open('xb') as log:
                while True:
                    data = os.read(self.process.stdout.fileno(), 4096)
                    if not data:
                        self.eof.set()
                        break
                    self.received += len(data)
                    with self.lock:
                        need(len(self.data) + len(data) <= 1048576, 'Bounded full-game console')
                        self.data.extend(data)
                    pending.extend(data)
                    while b'\n' in pending:
                        line, _, rest = pending.partition(b'\n')
                        pending = bytearray(rest)
                        safe = public_line(line)
                        if safe is None:
                            self.omitted += 1
                        else:
                            log.write(safe)
                            self.public += 1
                            if safe == b'BLE-GAME engineStopped=1\n':
                                self.engine_stopped = True
                            elif safe.startswith(b'BLE-GAME originalError=1 ') and len(self.original_errors) < 16:
                                fields = dict(re.findall(r'(file|line|function)=([A-Za-z0-9_.]+)', safe.decode('ascii')))
                                fields['line'] = int(fields['line'])
                                self.original_errors.append(fields)
        except BaseException as error:
            self.failure = dict(type=type(error).__name__, errno=getattr(error, 'errno', None))

    def text(self):
        need(self.failure is None, 'Console reader failure')
        with self.lock:
            return bytes(self.data).decode('ascii', errors='replace')

    def send(self, command):
        data = command.encode('ascii')
        need(len(data) <= 64 and self.process.poll() is None, 'Bounded owned console management command')
        need(self.process.stdin.write(data) == len(data), 'Complete management pipe write')
        self.process.stdin.flush()

    def wait(self, predicate, seconds, start=0):
        until = min(self.deadline, time.monotonic() + seconds)
        while True:
            result = predicate(self.text()[start:])
            if result:
                return result
            need(self.process.poll() is None, 'Guest stopped before observation')
            need(time.monotonic() < until, 'Bounded game observation deadline')
            time.sleep(.05)

    def game(self, predicate, seconds=40):
        until = min(self.deadline, time.monotonic() + seconds)
        while True:
            _, row = self.query_once(min(10, max(.01, until-time.monotonic())))
            if predicate(row):
                return row
            need(time.monotonic() < until, 'Bounded engine-state deadline')
            time.sleep(.25)

    def query_once(self, seconds):
        start = len(self.text())
        self.send('@BT STATUS\n')
        def complete(text):
            status = re.search(r'PMBT STATUS v=1 phase=\d+ error=\d+ adapter=[0-9A-F]{8} pairing=\d+ peers=\d+\r?\n', text)
            game = re.search(r'PMBT GAME v=1 [^\r\n]+\r?\n', text)
            return (status[0],game[0]) if status and game else None
        status, game = self.wait(complete, seconds, start)
        row = {k:int(v) for k,v in re.findall(r'(\w+)=(-?\d+)', game)}
        need(row['query'] > self.query, 'New complete engine-thread query receipt')
        self.query = row['query']
        fields = {k:v for k,v in re.findall(r'(\w+)=([0-9A-F]+)', status)}
        need(fields['error']=='0' and fields['adapter']=='00000000', 'Actual firmware reports a healthy owner')
        return fields,row


def run(args):
    out = args.output.resolve()
    need(not out.exists(), 'Fresh owned full-game output')
    out.mkdir(parents=True)
    inputs = {str(p.resolve()): sha(p) for p in [args.qemu, args.flash, args.sd]}
    need(inputs[str(args.qemu.resolve())] == args.qemu_sha256, 'Exact candidate QEMU')
    need(inputs[str(args.flash.resolve())] == args.flash_sha256, 'Exact pristine merged flash')
    need(inputs[str(args.sd.resolve())] == args.sd_sha256, 'Exact immutable FAT seed')
    flash, card = out/'flash.bin', out/'card.img'
    shutil.copyfile(args.flash, flash)
    shutil.copyfile(args.sd, card)
    with socket.socket() as reserve:
        reserve.bind(('127.0.0.1', 0))
        port = reserve.getsockname()[1]
    name = 'ble-game-' + uuid.uuid4().hex
    argv = [str(args.qemu), '-name', name, '-M',
        'esp32,st7789=on,sdspi=on,dac-rate=22050,dac-volume=100,audiodev=quiet', '-smp', '2',
        '-audiodev', 'none,id=quiet', '-L', str(args.rom), '-display', 'none',
        '-monitor', 'none', '-nic', 'none', '-S', '-no-reboot',
        '-global', 'driver=esp_soc.uart,property=fast-rx,value=on',
        '-drive', f'file={flash.as_posix()},if=mtd,format=raw',
        '-drive', f'file={card.as_posix()},if=sd,format=raw',
        '-qmp', f'tcp:127.0.0.1:{port},server=on,wait=off',
        '-chardev', 'stdio,id=console,signal=off', '-serial', 'chardev:console',
        '-serial', 'null', '-chardev', 'bt-test,id=bt,profile=ble-keyboard', '-serial', 'chardev:bt']
    (out/'argv.private.json').write_text(json.dumps(argv, indent=2))
    result = dict(passed=False,normalRomMtd=True,policy='Compatible',syntheticStoreOnly=True,
        firstPairingProven=False,radioOrCipherProven=False,legacyKeyboardInjection=False,
        diagnosticOnly=args.diagnostic_stop or args.diagnostic_heap,
        heapObservationOnly=args.diagnostic_heap,diagnosticComplete=False,guestPass=False,
        requireGameplay=args.require_gameplay,gameplayObserved=False,injectedReports=0,
        initialOnly=True,gameCounters='engine merge polls and edges; not decoded HID reports or continuous HID held state',
        stages=[],snapshots={},observations=[],quitAttempted=False,quitSucceeded=False,
        actualChildTerminal=None,consoleEof=False,readerJoined=False,forcedCleanup=False)
    process = monitor = console = None
    verified = False
    deadline = time.monotonic() + args.timeout
    stage = 'launch'
    try:
        with (out/'qemu.stderr.private.log').open('xb') as stderr:
            process = subprocess.Popen(argv, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                stderr=stderr, bufsize=0, creationflags=subprocess.CREATE_NO_WINDOW)
        monitor = QMP(port)
        need(monitor.call('query-name').get('name') == name, 'Exact owned full-game QMP identity')
        verified = True
        result['verifiedMonitorIdentity'] = True
        console = Console(process, out/'console.log', deadline)
        monitor.call('cont')
        stage = 'fresh-store-and-discovery'
        console.wait(lambda t: 'PMBT DIAG_STORE v=1 result=0\n' in t.replace('\r',''), 60)
        until = min(deadline,time.monotonic()+90)
        while True:
            fields,_ = console.query_once(10)
            if fields['phase']=='3' and fields['pairing']=='0' and fields['peers']=='1':
                break
            need(time.monotonic()<until,'Discovery did not reach one-peer selection')
            time.sleep(.25)
        start = len(console.text());console.send('@BT LIST\n')
        def listing(text):
            begin = re.search(r'PMBT LIST v=1 gen=(\d+) count=1 selected=1 dropped=0\r?\n',text)
            if not begin:
                return None
            gen = begin[1]
            return int(gen) if (f'PMBT END gen={gen}\n' in text.replace('\r','') and
                re.search(r'PMBT DEVICE gen='+gen+r' id=1 transport=BLE kind=HID ',text)) else None
        result['menuGeneration'] = console.wait(listing, 15, start)
        result['stages'].append('generic-full-table-list')
        def screen(label):
            path=out/(label+'.ppm');monitor.call('screendump',filename=str(path))
            data=path.read_bytes();need(data.startswith(b'P6\n') and len(data)<4194304,'Bounded actual display snapshot')
            result['snapshots'][label]=dict(bytes=len(data),sha256=sha(path))
        screen('bluetooth-menu')
        for command, action in [('@BT SELECT 1\n',7),('@BT CONNECT 1\n',3)]:
            start=len(console.text());console.send(command)
            console.wait(lambda t:'PMBT QUEUED ok=1\n' in t.replace('\r',''),10,start)
            console.wait(lambda t:f'PMBT RESULT action={action} ok=1\n' in t.replace('\r',''),10,start)
        stage='secure-loading-handoff'
        console.wait(lambda t:'PMBT GAME_HANDOFF v=1 external_hci=1\n' in t.replace('\r',''),180)
        initial=console.game(lambda row:row['ready']==1 and row['polls']>0,30)
        result['observations'].append(initial)
        result['stages'].append('real-menu-secure-engine-handoff')
        screen('engine-handoff')
        need(result['snapshots']['bluetooth-menu']['sha256']!=result['snapshots']['engine-handoff']['sha256'],
             'Actual display changed across the full menu/engine handoff')
        def inject(value):
            monitor.call('qom-set',path='/chardevs/bt',property='x-synthetic-keys',value=value)
            result['injectedReports'] += 1
        stage='hids-enter-transition'
        enter_epoch=len(console.text())
        inject('00 28 00 00 00 00 00')
        if args.diagnostic_stop or args.diagnostic_heap:
            stage='post-enter-stop-diagnosis'
            evidence=console.wait(heap_failure_evidence if args.diagnostic_heap else stop_evidence,
                                  60,enter_epoch)
            result['diagnosticEpoch']='after-first-enter-only'
            result['afterEnterErrorIdentities']=evidence['originalErrors']
            result['afterEnterEngineStopped']=evidence['engineStopped']
            if args.diagnostic_heap:
                result['afterEnterHeapFailures']=evidence['heapFailures']
                result['heapSnapshotTiming']='after-return, racing and non-atomic'
            result['diagnosticComplete']=True
            result['stages'].append('post-enter-original-error-and-engine-stop')
            # A collected expected-negative observation is never game acceptance.
            # Keep exit1/passed=false so its separately reviewed proof worker
            # must explicitly recognize this exact diagnostic contract.
            return False
        press=console.game(lambda row:row['press']>initial['press'],30)
        inject('00 00 00 00 00 00 00')
        released=console.game(lambda row:row['active']==0 and row['release']>initial['release'],30)
        result['observations'].extend([press,released])
        state=lambda row:(row['movie'],row['menu'],row['section'])
        transition=console.game(lambda row:state(row)!=state(initial) and row['ticks']>initial['ticks'],60)
        result['observations'].append(transition)
        result['stages'].append('hids-driven-real-engine-transition')
        if args.require_gameplay:
            stage='hids-start-game'
            menu_ready=console.game(lambda row:row['ready']==1 and row['movie']==0 and
                row['section']==0 and row['menu'] in (0,1),60)
            result['observations'].append(menu_ready)
            if menu_ready['menu']==1:
                # Select the real default Play item through the same HIDS path.
                # No internal menu/game state is written by this controller.
                inject('00 28 00 00 00 00 00')
                start_press=console.game(lambda row:row['press']>menu_ready['press'],30)
                inject('00 00 00 00 00 00 00')
                start_release=console.game(lambda row:row['active']==0 and
                    row['release']>menu_ready['release'] and row['query']>start_press['query'],30)
                result['observations'].extend([start_press,start_release])
                result['stages'].append('hids-selected-real-play-item')
            transition=console.game(lambda row:gameplay_row(row) and
                row['ticks']>=menu_ready['ticks'],60)
            result['observations'].append(transition)
            result['gameplayStartShipX']=transition['ship_x']
            result['stages'].append('real-gameplay-entered')
        stage='hids-direction-press-release'
        inject('00 4f 00 00 00 00 00')
        direction=console.game(lambda row:row['active_polls']>transition['active_polls'] and
            row['press']>transition['press'] and (not args.require_gameplay or
            gameplay_moved_right(row,transition)),30)
        if args.require_gameplay:
            result['gameplayObserved']=True
            result['gameplayMovedShipX']=direction['ship_x']
            result['stages'].append('hids-driven-actual-ship-movement')
        inject('00 00 00 00 00 00 00')
        final=console.game(lambda row:row['active']==0 and row['release']>transition['release'] and
            row['release']>=direction['release'] and row['query']>direction['query'] and
            (not args.require_gameplay or gameplay_row(row)),30)
        result['observations'].extend([direction,final]);result['stages'].append('hids-direction-merge-and-release')
        screen('engine-input')
        result['model']=monitor.call('qom-get',path='/chardevs/bt',property='x-synthetic-status')
        values=dict(item.split('=',1) for item in result['model'].split() if '=' in item)
        expected_reports=result['injectedReports']
        need(expected_reports in ((4,6) if args.require_gameplay else (4,)) and
             values.get('linked')=='1' and values.get('authenticated')=='1' and
             values.get('encrypted')=='1' and values.get('fault')=='0' and
             int(values['reports'])==expected_reports,
             'Exactly the declared admitted synthetic HIDS notifications and healthy final model')
        result['protocolPassed']=True
    except BaseException as error:
        result['failureKind']=type(error).__name__;result['failureStage']=stage
        trace=error.__traceback__
        while trace is not None:
            if Path(trace.tb_frame.f_code.co_filename).name==Path(__file__).name:
                result['failureSourceLine']=trace.tb_lineno
            trace=trace.tb_next
    finally:
        if verified and monitor is not None:
            try:
                result['model']=monitor.call('qom-get',path='/chardevs/bt',property='x-synthetic-status')
            except BaseException as error:
                result['modelQueryErrorType']=type(error).__name__
            result['quitAttempted']=True
            try:
                monitor.call('quit');result['quitSucceeded']=True
            except BaseException as error:
                result['quitErrorType']=type(error).__name__
        if process is not None:
            try:
                result['actualChildTerminal']=process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                result['forcedCleanup']=True;process.kill()
                try:result['actualChildTerminal']=process.wait(timeout=5)
                except BaseException as error:result['processWaitErrorType']=type(error).__name__
            if console is not None:
                result['consoleEof']=console.eof.wait(5)
                console.thread.join(timeout=5);result['readerJoined']=not console.thread.is_alive()
                result['consoleReaderFailure']=console.failure
                result['consoleBytes']=console.received
                result['engineStoppedObserved']=console.engine_stopped
                result['originalErrorIdentities']=list(console.original_errors)
            for stream in [process.stdin,process.stdout]:
                try:
                    if stream is not None:stream.close()
                except BaseException as error:result['pipeCloseErrorType']=type(error).__name__
        if monitor is not None:
            try:monitor.close()
            except BaseException as error:result['monitorCloseErrorType']=type(error).__name__
        result['inputsUnchanged']=all(Path(p).is_file() and sha(Path(p))==expected for p,expected in inputs.items())
        try:
            result['disposableSdSHA256']=sha(card)
        except BaseException as error:
            result['sdHashErrorType']=type(error).__name__
        result['passed']=bool(result.get('protocolPassed') and result['actualChildTerminal']==0 and
            result['quitSucceeded'] and result['consoleEof'] and result['readerJoined'] and
            not result.get('consoleReaderFailure') and not result['forcedCleanup'] and result['inputsUnchanged'] and
            (not args.require_gameplay or result['gameplayObserved']))
        result['guestPass']=result['passed'] and not (args.diagnostic_stop or args.diagnostic_heap)
        (out/'report.json').write_text(json.dumps(result,indent=2)+'\n')
    return result['passed']


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ['qemu','rom','flash','sd','output']:
        parser.add_argument('--'+name,type=Path,required=True)
    for name in ['qemu','flash','sd']:
        parser.add_argument('--'+name+'-sha256',required=True)
    parser.add_argument('--timeout',type=int,default=600,choices=[600])
    modes=parser.add_mutually_exclusive_group()
    modes.add_argument('--diagnostic-stop',action='store_true',
        help='Observe a post-Enter original-error/stop identity; always retain game acceptance false')
    modes.add_argument('--diagnostic-heap',action='store_true',
        help='Observe numeric post-malloc heap metadata and stop; never game acceptance')
    modes.add_argument('--require-gameplay',action='store_true',
        help='Select Play through HIDS and require actual ship movement with released input')
    args=parser.parse_args();passed=run(args)
    print(json.dumps(dict(passed=passed,fullGameInitialOnly=True)))
    return 0 if passed else 1
if __name__=='__main__':raise SystemExit(main())
