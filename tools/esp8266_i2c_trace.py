"""Bounded decoder for the optional SDK I2C callback observation fixture.

Decoded register values are private physical observations when the input came
from a board. Callers must keep them out of public reports and repositories.
No operation here opens a device, imports serial tools or executes firmware.
"""
import re

TARGETS = ((0x63, 0, 0), (0x63, 0, 3), (0x63, 0, 4), (0x63, 0, 5),
           (0x62, 1, 0), (0x62, 1, 1), (0x62, 1, 4), (0x62, 1, 5),
           (0x62, 1, 7), (0x62, 1, 10), (0x62, 1, 11))
PER_KEY_KIND = 8
LIMIT = len(TARGETS) * 2 * PER_KEY_KIND
META = re.compile(rb'ESP8266_I2C_META schema=1 records=(\d+) limit=(\d+) per_key_kind=(\d+)')
RECORD = re.compile(rb'ESP8266_I2C seq=(\d+) kind=([01]) key=([0-9a-f]{6}) in=([0-9a-f]{2}) out=([0-9a-f]{2}) c0=([0-9a-f]{8}) c1=([0-9a-f]{8}) phase=([0-7]) complete=1')
COUNTS = re.compile(rb'ESP8266_I2C_COUNTS key=(\d+) kind=([01]) stored=(\d+) dropped=(\d+)')


def need(condition, message):
    if not condition:
        raise ValueError(message)


def decode(raw):
    need(type(raw) is bytes and len(raw) <= 262144, 'UART input bound/type')
    declared = None
    records = []
    counts = {}
    completed = False
    observed = {(key, kind): 0 for key in range(len(TARGETS)) for kind in range(2)}
    for line in raw.split(b'\n')[:-1]:
        line = line.rstrip(b'\r')
        if not line.startswith(b'ESP8266_I2C'):
            continue
        need(not completed, 'I2C record after completion')
        if line == b'ESP8266_I2C_COMPLETE':
            need(declared is not None and len(records) == declared and
                 len(counts) == len(TARGETS) * 2, 'Incomplete I2C record/count set')
            completed = True
            continue
        match = META.fullmatch(line)
        if match:
            need(declared is None and not records and not counts, 'Repeated/misordered I2C metadata')
            declared, limit, quota = map(int, match.groups())
            need(0 <= declared <= LIMIT and limit == LIMIT and quota == PER_KEY_KIND,
                 'I2C schema bounds')
            continue
        need(declared is not None, 'I2C data before metadata')
        match = RECORD.fullmatch(line)
        if match:
            need(not counts, 'I2C data after count section')
            seq, kind = int(match[1]), int(match[2])
            packed = int(match[3], 16)
            target = ((packed >> 16) & 255, (packed >> 8) & 255, packed & 255)
            need(target in TARGETS, 'Undeclared I2C target')
            key = TARGETS.index(target)
            requested, returned = int(match[4], 16), int(match[5], 16)
            need(seq == len(records) and seq < declared and observed[key, kind] < PER_KEY_KIND,
                 'I2C sequence/quota bound')
            need((kind == 0 and requested == 0) or (kind == 1 and returned == 0),
                 'I2C read/write evidence fields')
            observed[key, kind] += 1
            records.append(dict(sequence=seq, kind=kind, block=target[0], host=target[1],
                                register=target[2], requested=requested, returned=returned,
                                cyclesBefore=int(match[6], 16), cyclesAfter=int(match[7], 16),
                                phase=int(match[8])))
            continue
        match = COUNTS.fullmatch(line)
        need(match is not None, 'Malformed I2C diagnostic line')
        key, kind, stored, dropped = map(int, match.groups())
        need(0 <= key < len(TARGETS) and (key, kind) not in counts and
             0 <= dropped <= 0xffffffff and 0 <= stored <= PER_KEY_KIND and
             stored == observed[key, kind], 'I2C count identity/bounds')
        counts[key, kind] = dict(key=key, kind=kind, stored=stored, dropped=dropped)
    need(completed, 'Missing complete I2C diagnostic frame')
    return dict(records=records, counts=list(counts.values()), complete=True,
                truncated=any(row['dropped'] for row in counts.values()),
                measurement='SDK callback arguments/results; bounded per-key prefix; intrusive observation; wrapping CPU cycles',
                hardwareDefaultsOrRfCalibrationQualified=False)
