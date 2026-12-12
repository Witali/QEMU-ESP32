"""Strict shared host/build contract for the finite LCD fixture."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent
EXPECTED_CASES = {'A': {'owner_core': 0, 'isr_core': 0},
                  'B': {'owner_core': 1, 'isr_core': 0},
                  'C': {'owner_core': 1, 'isr_core': 1}}


def load():
    value = json.loads((ROOT / 'transport.json').read_text())
    expected = {'schema': 1, 'observer_profile': 'lcd-fixture', 'draw_count': 4000,
                'host_deadline_seconds': 120, 'buffers': 2, 'queue_depth': 3,
                'width': 320, 'stripe_rows': 8, 'clock_hz': 80000000,
                'sck': 14, 'mosi': 13, 'cs': 15, 'dc': 2, 'reset': -1, 'backlight': 21}
    if any(value.get(k) != v for k, v in expected.items()) or value.get('cases') != EXPECTED_CASES:
        raise ValueError('Finite transport/case contract changed; explicit review required')
    return value


def check_done(record, case):
    c = load()
    if case not in c['cases']:
        raise ValueError('Only A/B/C are admitted')
    expected = {'case_code': ord(case), 'owner_core': c['cases'][case]['owner_core'],
                'expected_isr_core': c['cases'][case]['isr_core'],
                'owner_core_mask': 1 << c['cases'][case]['owner_core'],
                'callback_core_mask': 1 << c['cases'][case]['isr_core'],
                'submitted': c['draw_count'], 'callbacks': c['draw_count'],
                'api_active': 0, 'api_overlaps': 0, 'canary_failures': 0,
                'owner_failures': 0, 'isr_core_failures': 0,
                'task_event_count': 2*c['draw_count']+4, 'isr_event_count': c['draw_count'],
                'setup_complete': 1, 'cleanup_complete': 1, 'done': 1}
    if any(type(record.get(k)) is not int or record[k] != v for k, v in expected.items()):
        raise ValueError('Finite fixture oracle failed; no guessed/default counters')
    if type(record.get('inflight_peak')) is not int or not 1 <= record['inflight_peak'] <= 2:
        raise ValueError('In-flight count violates the two-buffer contract')
    return True
