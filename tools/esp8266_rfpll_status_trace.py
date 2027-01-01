"""Decode the passive RFPLL-named SDK observation frame.

Returned bytes/counters are private when the input comes from a board. Keep
decoded captures local. This module performs no device access or firmware work.
"""
import re

PHASES = 8
CHANGE_LIMIT = 64
SDK_POLL_MASK = 1 << 7  # Actual wait_rfpll_cal_end consumes only this bit.
MAX_UART_BYTES = 262144
UINT32_MAX = 0xffffffff
META = re.compile(rb'ESP8266_RFPLL_STATUS_META schema=1 reads=(\d+) phases=8 change_limit=64 changes=(\d+) dropped=(\d+) invalid_phase=(\d+) saturated=(\d+)')
PHASE = re.compile(rb'ESP8266_RFPLL_STATUS_PHASE index=(\d+) reads=(\d+) false=(\d+) true=(\d+) first=([0-9a-f]{2}) last=([0-9a-f]{2}) c0=([0-9a-f]{8}) c1=([0-9a-f]{8}) value_changes=(\d+)')
CHANGE = re.compile(rb'ESP8266_RFPLL_STATUS_CHANGE seq=(\d+) read=(\d+) phase=(\d+) value=([0-9a-f]{2}) cycle=([0-9a-f]{8})')


def need(value, message):
    if not value:
        raise ValueError(message)


def decode(raw):
    need(type(raw) is bytes and len(raw) <= MAX_UART_BYTES, 'Bounded UART bytes required')
    metadata = None
    phases, events = [], []
    complete = False
    for line in raw.split(b'\n')[:-1]:
        line = line.rstrip(b'\r')
        if not line.startswith(b'ESP8266_RFPLL_STATUS'):
            continue
        need(not complete, 'Status record after completion')
        if line == b'ESP8266_RFPLL_STATUS_COMPLETE':
            need(metadata is not None and len(phases) == PHASES and
                 len(events) == metadata['changes'], 'Incomplete status frame')
            complete = True
            continue
        match = META.fullmatch(line)
        if match:
            need(metadata is None and not phases and not events, 'Repeated status metadata')
            numbers = list(map(int, match.groups()))
            need(all(0 <= n <= UINT32_MAX for n in numbers), 'Status metadata uint32 bounds')
            reads, changes, dropped, invalid, saturated = numbers
            need(invalid == 0 and saturated == 0, 'Invalid-phase or saturated observation')
            need(changes <= CHANGE_LIMIT and changes + dropped <= reads and
                 (dropped == 0 or changes == CHANGE_LIMIT), 'Change-prefix bounds')
            need((reads == 0) == (changes == 0), 'First nonempty read must be retained')
            metadata = dict(reads=reads, changes=changes, dropped=dropped)
            continue
        need(metadata is not None, 'Status data before metadata')
        match = PHASE.fullmatch(line)
        if match:
            need(not events and int(match[1]) == len(phases) < PHASES, 'Ordered unique status phases')
            reads, false, true, changes = [int(match[i]) for i in (2, 3, 4, 9)]
            need(all(0 <= n <= UINT32_MAX for n in (reads, false, true, changes)), 'Phase uint32 bounds')
            first, last, before, after = [int(match[i], 16) for i in (5, 6, 7, 8)]
            need(false + true == reads, 'Phase predicate/read counts')
            if reads:
                need(changes < reads and (first == last or changes > 0), 'Phase value-change bounds')
                for value in (first, last):
                    need((true if value & SDK_POLL_MASK else false) > 0, 'Phase endpoint/predicate identity')
                if changes == 0:
                    need((true if first & SDK_POLL_MASK else false) == reads, 'Constant phase predicate count')
            else:
                need(false == true == changes == first == last == before == after == 0,
                     'Empty phase identity')
            phases.append(dict(index=len(phases), reads=reads, predicateFalse=false,
                predicateTrue=true, first=first, last=last, firstCycle=before,
                lastCycle=after, valueChanges=changes))
            continue
        match = CHANGE.fullmatch(line)
        need(match is not None and len(phases) == PHASES, 'Malformed/misordered status change')
        seq, ordinal, phase = [int(match[i]) for i in (1, 2, 3)]
        value, cycle = int(match[4], 16), int(match[5], 16)
        need(seq == len(events) < metadata['changes'] and 0 <= phase < PHASES and
             (events[-1]['read'] if events else 0) < ordinal <= metadata['reads'],
             'Status change sequence/range')
        if events:
            need((value, phase) != (events[-1]['value'], events[-1]['phase']), 'Redundant change record')
        else:
            need(ordinal == 1, 'First status read missing')
        events.append(dict(read=ordinal, phase=phase, value=value, cycle=cycle))
    need(complete and metadata is not None, 'Complete status frame required')
    need(sum(p['reads'] for p in phases) == metadata['reads'], 'Complete phase/read counts')
    for phase in phases:
        first = next((e for e in events if e['phase'] == phase['index']), None)
        if first:
            need(first['value'] == phase['first'] and first['cycle'] == phase['firstCycle'],
                 'First event/phase observation identity')
    if metadata['dropped'] == 0:
        observed = [dict(reads=0, predicateFalse=0, predicateTrue=0,
                         first=None, last=None, valueChanges=0) for _ in range(PHASES)]
        for index, event in enumerate(events):
            end = events[index+1]['read'] - 1 if index+1 < len(events) else metadata['reads']
            length = end - event['read'] + 1
            phase = observed[event['phase']]
            phase['reads'] += length
            phase['predicateTrue' if event['value'] & SDK_POLL_MASK else 'predicateFalse'] += length
            if phase['first'] is None:
                phase['first'] = event['value']
            elif phase['last'] != event['value']:
                phase['valueChanges'] += 1
            phase['last'] = event['value']
        for index, actual in enumerate(observed):
            for key in ('reads', 'predicateFalse', 'predicateTrue', 'valueChanges'):
                need(actual[key] == phases[index][key], 'Change runs/phase counters differ')
            if actual['reads']:
                need(actual['first'] == phases[index]['first'] and actual['last'] == phases[index]['last'],
                     'Change runs/first-last bytes differ')
    return dict(complete=True, reads=metadata['reads'], phases=phases,
                changes=events, droppedChanges=metadata['dropped'],
                changePrefixTruncated=metadata['dropped'] != 0,
                measurement='Successful SDK read returns; post-return journal order; wrapping CCOUNT; intrusive observation',
                hardwareDefaultsResetLatencyOrCalibrationQualified=False)
