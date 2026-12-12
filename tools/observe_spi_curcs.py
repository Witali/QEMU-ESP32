#!/usr/bin/env python3
"""Wrap the original functional controller with read-only, post-fatal QMP capture.

No firmware/model mutation, debugger, breakpoint, instruction patch or additional
QMP client. The original fatal predicate is always rethrown. Raw state remains
inside the original controller's explicitly selected local output directory.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import runpy
import sys
import time

sys.dont_write_bytecode = True
QEMU_SHA = 'b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def unwrap(die):
    for _ in range(12):
        if die.tag in ('DW_TAG_typedef', 'DW_TAG_const_type', 'DW_TAG_volatile_type', 'DW_TAG_atomic_type'):
            die = die.get_DIE_from_attribute('DW_AT_type')
        else:
            return die
    raise ValueError('Bounded DWARF type resolution failed')


def type_bytes(die):
    die = unwrap(die)
    if 'DW_AT_byte_size' in die.attributes:
        return die.attributes['DW_AT_byte_size'].value
    if die.tag == 'DW_TAG_array_type':
        count = 1
        for child in die.iter_children():
            if child.tag == 'DW_TAG_subrange_type':
                if 'DW_AT_count' in child.attributes:
                    count *= child.attributes['DW_AT_count'].value
                elif 'DW_AT_upper_bound' in child.attributes:
                    lower = child.attributes.get('DW_AT_lower_bound')
                    count *= child.attributes['DW_AT_upper_bound'].value - (lower.value if lower else 0) + 1
                else:
                    return None
        item = type_bytes(die.get_DIE_from_attribute('DW_AT_type'))
        return item * count if item is not None else None
    return None


def structure(die):
    die = unwrap(die)
    size = die.attributes.get('DW_AT_byte_size')
    if die.tag != 'DW_TAG_structure_type' or size is None:
        return None
    fields = {}
    for child in die.iter_children():
        if child.tag != 'DW_TAG_member':
            continue
        name, location = child.attributes.get('DW_AT_name'), child.attributes.get('DW_AT_data_member_location')
        if name is None or location is None or not isinstance(location.value, int):
            continue
        value_type = unwrap(child.get_DIE_from_attribute('DW_AT_type'))
        value_size = type_bytes(value_type)
        if value_size is not None:
            fields[name.value.decode()] = {'offset': location.value, 'bytes': value_size}
    return {'bytes': size.value, 'fields': fields}


def layout_contract(profile):
    common_symbols = {'bus_driver_ctx', 'pxCurrentTCBs'}
    common_types = {'spi_host_t', 'spi_bus_lock_t', 'spi_bus_attr_t', 'tskTaskControlBlock'}
    if profile == 'game':
        return (common_symbols | {'active_transfer', 'field'},
                common_types | {'pm_lcd_transfer_t', 'field_state'}, 'pm_field_present.c')
    if profile == 'lcd-fixture':
        return (common_symbols | {'spi_probe_state', 'spi_probe_task_events', 'spi_probe_isr_events'},
                common_types | {'spi_probe_state_t'}, 'probe.c')
    raise ValueError('Unknown explicit observer profile')


def validate_layout(profile, symbols, types):
    required_symbols, required_types, _ = layout_contract(profile)
    if set(symbols) != required_symbols or not required_types <= types.keys():
        raise ValueError('Incomplete exact ELF diagnostic layout')
    if profile == 'lcd-fixture':
        names = {'case_code', 'owner_core', 'expected_isr_core', 'owner_core_mask',
                 'callback_core_mask', 'submitted', 'callbacks', 'api_active', 'api_overlaps',
                 'canary_failures', 'owner_failures', 'isr_core_failures', 'task_event_count',
                 'isr_event_count', 'inflight_peak', 'setup_complete', 'cleanup_complete', 'done'}
        if not names <= types['spi_probe_state_t']['fields'].keys():
            raise ValueError('Incomplete fixture state; no fabricated game fields')
        scalar_fields = {
            'spi_probe_state_t': names,
            'spi_host_t': {'id', 'cur_cs', 'bus_attr', 'device_acquiring_lock', 'polling'},
            'spi_bus_attr_t': {'lock'},
            'spi_bus_lock_t': {'status', 'acquiring_dev', 'in_isr', 'acq_dev_bg_active', 'host_id'},
        }
        for kind, required in scalar_fields.items():
            spec = types[kind]
            for name in required:
                item = spec['fields'].get(name)
                if not item or item['bytes'] not in (1, 2, 4) or not 0 <= item['offset'] < item['offset'] + item['bytes'] <= spec['bytes']:
                    raise ValueError('Invalid fixture scalar layout')
        task_name = types['tskTaskControlBlock']['fields'].get('pcTaskName', {})
        if task_name.get('bytes') != 16 or not 0 <= task_name['offset'] <= types['tskTaskControlBlock']['bytes'] - 16:
            raise ValueError('Fixture requires exact 16-byte task names')
        if symbols['spi_probe_state']['bytes'] != types['spi_probe_state_t']['bytes']:
            raise ValueError('Fixture state symbol/type sizes differ')
        for name in ('spi_probe_task_events', 'spi_probe_isr_events'):
            if symbols[name]['bytes'] != 64 * 16:
                raise ValueError('Fixture event-ring size differs from declared source')


def elf_layout(path, profile='game'):
    from elftools.elf.elffile import ELFFile
    wanted_symbols, wanted_types, fixture_cu = layout_contract(profile)
    wanted = wanted_types - {'field_state'}
    symbols, types = {}, {}
    with path.open('rb') as stream:
        elf = ELFFile(stream)
        if elf.elfclass != 32 or not elf.little_endian:
            raise ValueError('Only the frozen32-bit little-endian ELF is admitted')
        for symbol in elf.get_section_by_name('.symtab').iter_symbols():
            if symbol.name in wanted_symbols and symbol['st_size']:
                if symbol.name in symbols:
                    raise ValueError('Ambiguous diagnostic symbol')
                symbols[symbol.name] = {'address': int(symbol['st_value']), 'bytes': int(symbol['st_size'])}
        for cu in elf.get_dwarf_info().iter_CUs():
            attr = cu.get_top_DIE().attributes.get('DW_AT_name')
            name = attr.value.decode(errors='replace').replace('\\', '/') if attr else ''
            if not any(name.endswith(file) for file in ('spi_master.c', 'spi_bus_lock.c', fixture_cu, 'tasks.c')):
                continue
            for die in cu.iter_DIEs():
                attr = die.attributes.get('DW_AT_name')
                name = attr.value.decode(errors='replace') if attr else ''
                if name in wanted and die.tag in ('DW_TAG_structure_type', 'DW_TAG_typedef'):
                    result = structure(die)
                    if result:
                        if name in types and types[name] != result:
                            raise ValueError('Conflicting DWARF type layout')
                        types[name] = result
                if profile == 'game' and name == 'field' and die.tag == 'DW_TAG_variable' and 'DW_AT_type' in die.attributes:
                    result = structure(die.get_DIE_from_attribute('DW_AT_type'))
                    if result and {'phase', 'transfer', 'words'} <= result['fields'].keys():
                        types['field_state'] = result
    validate_layout(profile, symbols, types)
    result = {'elf_sha256': digest(path), 'symbols': symbols, 'types': types}
    if profile != 'game':
        result['profile'] = profile
    return result


class MemoryReader:
    def __init__(self, command):
        self.command = command

    def read(self, address, size):
        if not (0 < size <= 4096 and 0x3ff80000 <= address < address + size <= 0x40000000):
            raise ValueError('Diagnostic read outside declared internal DRAM')
        start = address & ~3
        count = (address + size - start + 3) // 4
        result = self.command('human-monitor-command', **{'command-line': f'xp /{count}wx 0x{start:x}'})
        values = []
        for line in str(result).splitlines():
            if ':' in line:
                values.extend(int(value, 16) for value in re.findall(r'\b0x([0-9a-fA-F]{8})\b', line.split(':', 1)[1]))
        if len(values) != count:
            raise ValueError('Incomplete QMP memory read; no guessed values')
        raw = b''.join(value.to_bytes(4, 'little') for value in values)
        return raw[address - start:address - start + size]

    def word(self, address):
        return int.from_bytes(self.read(address, 4), 'little')

    def fields(self, address, spec, names):
        raw = self.read(address, spec['bytes'])
        result = {}
        for name in names:
            item = spec['fields'][name]
            if item['bytes'] > 4:
                raise ValueError('Non-scalar field not admitted')
            result[name] = int.from_bytes(raw[item['offset']:item['offset'] + item['bytes']], 'little')
        return result


def uart_fault_phase(text):
    """Reject known reset/new-boot state; absence of a marker is not proof."""
    fatal = re.search(r'Guru Meditation|assert failed|abort\(\)', text)
    if fatal is None:
        return {'fault_ownership_validity': 'unproven', 'reason': 'fatal-marker-not-observed'}
    tail = text[fatal.end():]
    patterns = {
        'reset-announced': r'Rebooting\.{0,3}|Restarting\.{0,3}',
        'rom-reset-line': r'rst:0x[0-9a-fA-F]+',
        'cpu-reset-name': r'SW_CPU_RESET|SW_RESET|TG[01]WDT_SYS_RESET',
        'idf-new-boot': r'boot:\s+ESP-IDF',
        'rom-new-boot': r'ESP-ROM:|ets\s+(?:Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec)\s',
    }
    found = [name for name, pattern in patterns.items() if re.search(pattern, tail)]
    return {'fault_ownership_validity': 'invalid' if found else 'unproven',
            'reason': 'reset-announced-or-new-boot' if found else 'no-reset-marker-observed',
            'reset_markers_after_first_fatal': found,
            'exact_preceding_interleaving_observed': False}


def saved_uart_fault_phase(state):
    try:
        with (state / 'uart.log').open('rb') as stream:
            raw = stream.read(16 * 1024 * 1024 + 1)
        if len(raw) > 16 * 1024 * 1024:
            return {'fault_ownership_validity': 'unproven', 'reason': 'uart-exceeds-read-bound'}
        return uart_fault_phase(raw.decode(errors='replace'))
    except OSError:
        return {'fault_ownership_validity': 'unproven', 'reason': 'uart-unavailable'}


def capture(qmp, state, layout):
    deadline = time.perf_counter() + 15
    def command(name, **args):
        remaining = deadline - time.perf_counter()
        if remaining <= 0:
            raise TimeoutError('Post-fatal capture deadline')
        qmp.socket.settimeout(min(2, remaining))
        return qmp.execute(name, **args)
    command('stop')
    status = command('query-status')
    if status.get('running'):
        raise RuntimeError('Target did not stop; no state claimed')
    result = {'post_fatal_only': True, 'exact_preceding_interleaving_observed': False,
              'status': status, 'cpu_info': command('query-cpus-fast'), 'cpu_registers': [],
              'spi_hosts': {}, 'errors': [], 'uart_fault_phase': saved_uart_fault_phase(state)}
    def save():
        (state / 'spi-post-fatal.json').write_text(json.dumps(result, indent=2) + '\n')
    def attempt(label, callback):
        try:
            callback()
        except Exception as error:
            result['errors'].append({'step': label, 'error_type': type(error).__name__})
        save()
    save()
    for cpu in (0, 1):
        command('human-monitor-command', **{'command-line': f'cpu {cpu}'})
        result['cpu_registers'].append(command('human-monitor-command', **{'command-line': 'info registers'}))
    read = MemoryReader(command)
    sym, types = layout['symbols'], layout['types']
    def host(index):
        address = read.word(sym['bus_driver_ctx']['address'] + index * 4)
        row = {'context_address': address}
        result['spi_hosts'][str(index)] = row
        if not address:
            return
        row['host'] = read.fields(address, types['spi_host_t'],
                                  ['id', 'cur_cs', 'bus_attr', 'device_acquiring_lock', 'polling'])
        attr = row['host']['bus_attr']
        lock = read.fields(attr, types['spi_bus_attr_t'], ['lock'])['lock']
        row['lock_address'] = lock
        row['lock'] = read.fields(lock, types['spi_bus_lock_t'],
                                  ['status', 'acquiring_dev', 'in_isr', 'acq_dev_bg_active', 'host_id'])
    for index in (1, 2):
        attempt('spi-host-' + str(index), lambda index=index: host(index))
    def field_state():
        active = read.word(sym['active_transfer']['address'])
        result['active_transfer_address'] = active
        if active:
            result['active_transfer'] = read.fields(active, types['pm_lcd_transfer_t'],
                                                     ['x', 'y', 'width', 'height', 'next_y', 'stripe', 'pending', 'ok'])
        result['field'] = read.fields(sym['field']['address'], types['field_state'],
                                      ['words', 'phase', 'submitted', 'completed', 'errors', 'transfer_started'])
    if layout.get('profile', 'game') == 'game':
        attempt('field', field_state)
    elif layout['profile'] == 'lcd-fixture':
        def fixture_state():
            spec = types['spi_probe_state_t']
            result['fixture_state'] = read.fields(sym['spi_probe_state']['address'], spec, list(spec['fields']))
            for name in ('spi_probe_task_events', 'spi_probe_isr_events'):
                entry = sym[name]
                result[name + '_hex'] = read.read(entry['address'], entry['bytes']).hex()
        attempt('lcd-fixture', fixture_state)
    else:
        raise ValueError('Unknown snapshot profile')
    result['tasks'] = []
    tcb = types['tskTaskControlBlock']
    def task(cpu):
        address = read.word(sym['pxCurrentTCBs']['address'] + cpu * 4)
        name = read.read(address + tcb['fields']['pcTaskName']['offset'], 16)
        result['tasks'].append({'cpu': cpu, 'tcb': address, 'name_bytes_hex': name.hex(),
                                'name': name.split(b'\0')[0].decode('ascii', errors='replace')})
    for cpu in (0, 1):
        attempt('task-' + str(cpu), lambda cpu=cpu: task(cpu))
    result['uart_fault_phase'] = saved_uart_fault_phase(state)
    result['capture_complete'] = not result['errors']
    save()
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--runner', required=True, type=Path)
    parser.add_argument('--elf', required=True, type=Path)
    parser.add_argument('runner_args', nargs=argparse.REMAINDER)
    args = parser.parse_args()
    runner = args.runner.resolve(strict=True)
    forwarded = args.runner_args[1:] if args.runner_args[:1] == ['--'] else args.runner_args
    if '--test' not in forwarded or '--state-directory' not in forwarded:
        raise ValueError('Explicit original functional test/output arguments required')
    for flag, value in {'--display': 'none', '--audio-driver': 'none',
                        '--clock-mode': 'icount', '--sd-timing': 'compat'}.items():
        if flag not in forwarded or forwarded[forwarded.index(flag) + 1] != value:
            raise ValueError('Only the admitted fixed functional settings are supported')
    if '--qemu-executable' not in forwarded or digest(Path(forwarded[forwarded.index('--qemu-executable') + 1])) != QEMU_SHA:
        raise ValueError('Pinned b9 executable required')
    state = Path(forwarded[forwarded.index('--state-directory') + 1]).resolve()
    if state.exists():
        raise ValueError('Use a fresh output directory; preserve earlier controls')
    layout = elf_layout(args.elf.resolve(strict=True))
    sys.path.insert(0, str(runner.parent))
    import original_engine_test as engine
    original_smoke, original_assert = engine.smoke_test, engine.assert_engine_uart
    observer = {'fatal_seen': False, 'capture_completed': False, 'full_predicates_changed': False}

    def observed_smoke(process, port, output, flash, QMP, wait_until, read_ppm, expected_sd=None):
        holder = {}
        def monitored_qmp(*values, **kwargs):
            value = QMP(*values, **kwargs)
            holder['qmp'] = value
            return value
        def observed_assert(value):
            try:
                return original_assert(value)
            except RuntimeError:
                if not observer['fatal_seen']:
                    observer['fatal_seen'] = True
                    try:
                        result = capture(holder['qmp'], output, layout)
                        observer['capture_saved'] = True
                        observer['capture_completed'] = result['capture_complete']
                    except Exception as error:
                        observer['capture_error_type'] = type(error).__name__
                raise
        if Path(output).resolve() != state:
            raise ValueError('Original controller output differs from admitted state directory')
        (state / 'elf-state-layout.json').write_text(json.dumps(layout, indent=2) + '\n')
        (state / 'owned-qemu.json').write_text(json.dumps({'pid': process.pid}) + '\n')
        engine.assert_engine_uart = observed_assert
        try:
            return original_smoke(process, port, output, flash, monitored_qmp, wait_until, read_ppm, expected_sd)
        finally:
            engine.assert_engine_uart = original_assert
            (state / 'fatal-observer.json').write_text(json.dumps(observer, indent=2) + '\n')
    engine.smoke_test = observed_smoke
    try:
        sys.argv = [str(runner), *forwarded]
        runpy.run_path(str(runner), run_name='__main__')
    finally:
        engine.smoke_test = original_smoke


if __name__ == '__main__':
    main()
