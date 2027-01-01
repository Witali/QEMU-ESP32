"""Decode selected wrapped-SDK completion order; physical values stay private.

The journal is post-return and intrusive. It cannot establish atomic bus order,
the cause of a transition, reset defaults or analog latency on its own.
"""
import re

UINT32_MAX = (1 << 32) - 1
EVENT_LIMIT = 128
PHASES = 8
READ, WRITE = 0, 1
STATUS_KEY = 0x620107
META = re.compile(rb'ESP8266_RFPLL_ORDER_META schema=1 operations=(\d+) reads=(\d+) writes=(\d+) repeated=(\d+) limit=(\d+) stored=(\d+) dropped=(\d+) invalid_phase=(\d+) saturated=(\d+)')
EVENT = re.compile(rb'ESP8266_RFPLL_ORDER_EVENT seq=(\d+) operation=(\d+) kind=([01]) key=([0-9a-f]{6}) value=([0-9a-f]{2}) phase=(\d+) cycle=([0-9a-f]{8})')


def need(condition, message):
    if not condition:
        raise ValueError(message)


def decode(raw):
    need(type(raw) is bytes and len(raw) <= 262144, 'Order input bound/type')
    metadata, events, complete = None, [], False
    for line in raw.split(b'\n')[:-1]:
        line = line.rstrip(b'\r')
        if not line.startswith(b'ESP8266_RFPLL_ORDER'):
            continue
        need(not complete, 'Order data after completion')
        if line == b'ESP8266_RFPLL_ORDER_COMPLETE':
            need(metadata is not None and len(events) == metadata['stored'],
                 'Incomplete order frame')
            complete = True
            continue
        match = META.fullmatch(line)
        if match:
            need(metadata is None and not events, 'Repeated order metadata')
            numbers = list(map(int, match.groups()))
            need(all(0 <= n <= UINT32_MAX for n in numbers), 'Order uint32 bounds')
            operations, reads, writes, repeated, limit, stored, dropped, invalid, saturated = numbers
            need(limit == EVENT_LIMIT and stored <= limit and invalid == saturated == 0,
                 'Order schema/error counters')
            need(operations == reads + writes == stored + dropped + repeated and
                 repeated <= reads and (dropped == 0 or stored == limit),
                 'Order counter identities/prefix')
            metadata = dict(operations=operations, reads=reads, writes=writes,
                            repeatedReads=repeated, stored=stored, dropped=dropped)
            continue
        need(metadata is not None, 'Order event before metadata')
        match = EVENT.fullmatch(line)
        need(match is not None, 'Malformed order line')
        seq, ordinal, kind = map(int, match.groups()[:3])
        key, value = int(match[4], 16), int(match[5], 16)
        phase, cycle = int(match[6]), int(match[7], 16)
        block, host, reg = key >> 16, (key >> 8) & 255, key & 255
        need(seq == len(events) < metadata['stored'] and
             1 <= ordinal <= metadata['operations'] and 0 <= phase < PHASES,
             'Order event sequence/range')
        need((kind == READ and key == STATUS_KEY) or
             (kind == WRITE and (block, host) in ((0x62, 1), (0x63, 0))),
             'Order target/kind')
        if not events:
            need(ordinal == 1, 'Order prefix must begin at first operation')
        else:
            previous = events[-1]
            need(ordinal > previous['operation'], 'Order operation monotonicity')
            if previous['kind'] == WRITE:
                need(ordinal == previous['operation'] + 1,
                     'First operation after write cannot be compressed')
            if previous['kind'] == kind == READ:
                need((phase, value) != (previous['phase'], previous['value']),
                     'Redundant order read event')
        events.append(dict(operation=ordinal, kind=kind, block=block, host=host,
                           register=reg, value=value, phase=phase, cycle=cycle))
    need(complete, 'Missing complete order frame')
    if metadata['dropped'] == 0:
        stored_reads = sum(e['kind'] == READ for e in events)
        need(metadata['reads'] == stored_reads + metadata['repeatedReads'] and
             metadata['writes'] == len(events) - stored_reads,
             'Complete order read/write reconstruction')
        if events and events[-1]['kind'] == WRITE:
            need(events[-1]['operation'] == metadata['operations'],
                 'Trailing operations after write require a stored first read')
        if not events:
            need(metadata['operations'] == 0, 'Missing first order event')
    return dict(complete=True, **metadata, events=events,
                eventPrefixTruncated=metadata['dropped'] != 0,
                measurement='Selected SDK post-return journal; repeated unchanged reads compressed; intrusive; wrapping CPU cycles',
                atomicBusOrderCauseResetLatencyOrCalibrationQualified=False)
