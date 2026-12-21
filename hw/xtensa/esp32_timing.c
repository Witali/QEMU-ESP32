/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/xtensa/esp32_timing.h"

typedef struct CacheUndo {
    size_t base;
    Esp32TimingLine old[ESP32_TIMING_MAX_WAYS];
} CacheUndo;

static bool add(uint64_t *value, uint64_t extra)
{
    if (extra > UINT64_MAX - *value) {
        return false;
    }
    *value += extra;
    return true;
}

static uint64_t larger(uint64_t a, uint64_t b)
{
    return a > b ? a : b;
}

static bool power_two(uint32_t n)
{
    return n && !(n & (n - 1));
}

static bool profile_valid(const Esp32TimingProfile *p, size_t count)
{
    if (!p || p->schema != ESP32_TIMING_SCHEMA || !p->id || !*p->id ||
        !p->source_kind || !p->calibration_required ||
        (strcmp(p->source_kind, "synthetic") &&
         strcmp(p->source_kind, "estimate")) ||
        !power_two(p->cache_sets) || p->cache_sets > 1024 ||
        !p->cache_ways || p->cache_ways > ESP32_TIMING_MAX_WAYS ||
        !power_two(p->cache_line_bytes) || p->cache_line_bytes < 8 ||
        p->cache_line_bytes > 4096 ||
        count != (size_t)ESP32_TIMING_CORES * p->cache_sets * p->cache_ways) {
        return false;
    }
    for (unsigned i = 0; i < ESP32_TIMING_CLASSES; i++) {
        if (p->op[i].covered && (p->op[i].unit >= ESP32_TIMING_CLASSES ||
                                 !p->op[i].issue_cycles ||
                                 !p->op[i].unit_cycles)) {
            return false;
        }
    }
    return true;
}

Esp32TimingResult esp32_timing_init(Esp32TimingModel *m, Esp32TimingMode mode,
    const Esp32TimingProfile *p, Esp32TimingLine *lines, size_t count)
{
    if (!m || (mode != ESP32_TIMING_FAST && mode != ESP32_TIMING_ACCOUNT_ONLY)) {
        return ESP32_TIMING_INVALID;
    }
    memset(m, 0, sizeof(*m));
    m->mode = mode;
    if (mode == ESP32_TIMING_FAST) {
        return ESP32_TIMING_DISABLED; /* Do not inspect or touch cache storage. */
    }
    if (!lines || !profile_valid(p, count)) {
        m->error = ESP32_TIMING_INVALID;
        return m->error;
    }
    m->profile = p;
    m->lines = lines;
    m->line_count = count;
    memset(lines, 0, sizeof(*lines) * count);
    return ESP32_TIMING_OK;
}

static bool access_valid(const Esp32TimingAccess *a)
{
    if (!a->present) {
        return true;
    }
    if (a->region >= ESP32_TIMING_REGIONS || !a->bytes || a->bytes > 8 ||
        a->bytes - 1 > UINT64_MAX - a->physical_address ||
        (a->bank != ESP32_TIMING_NO_BANK && a->bank >= ESP32_TIMING_BANKS)) {
        return false;
    }
    /* Bank-crossing transfers are outside this accounting prototype. */
    return a->bank == ESP32_TIMING_NO_BANK ||
        a->physical_address / 32768 ==
        (a->physical_address + a->bytes - 1) / 32768;
}

Esp32TimingResult esp32_timing_begin(Esp32TimingModel *m,
    const Esp32TimingInstruction *insn)
{
    if (!m || !insn) {
        return ESP32_TIMING_INVALID;
    }
    if (m->mode == ESP32_TIMING_FAST) {
        return ESP32_TIMING_DISABLED;
    }
    if (m->error) {
        return m->error;
    }
    if (m->pending) {
        return ESP32_TIMING_PENDING;
    }
    if (insn->core >= ESP32_TIMING_CORES || insn->op >= ESP32_TIMING_CLASSES ||
        !access_valid(&insn->fetch) || !access_valid(&insn->data) ||
        (insn->taken && insn->op != ESP32_TIMING_BRANCH &&
                        insn->op != ESP32_TIMING_CALL)) {
        return ESP32_TIMING_INVALID;
    }
    if (!m->profile->op[insn->op].covered ||
        (insn->fetch.present && !m->profile->region[insn->fetch.region].covered) ||
        (insn->data.present && !m->profile->region[insn->data.region].covered)) {
        if (!add(&m->unknown_events, 1)) {
            m->error = ESP32_TIMING_OVERFLOW;
        } else {
            m->error = ESP32_TIMING_UNKNOWN;
        }
        return m->error; /* No invented fallback cost or timeline progress. */
    }
    m->instruction = *insn;
    m->pending = true;
    return ESP32_TIMING_OK;
}

static bool cache_touch(Esp32TimingModel *m, unsigned core, uint64_t address,
    CacheUndo undo[4], unsigned *used, bool *hit)
{
    const Esp32TimingProfile *p = m->profile;
    uint64_t number = address / p->cache_line_bytes;
    size_t base = ((size_t)core * p->cache_sets + number % p->cache_sets) *
                  p->cache_ways;
    Esp32TimingLine *set = m->lines + base;
    unsigned saved, victim = 0;
    uint8_t rank;
    bool invalid = false;

    for (saved = 0; saved < *used && undo[saved].base != base; saved++) {
        /* Search the bounded set snapshots already taken by this instruction. */
    }
    if (saved == *used) {
        if (*used == 4) {
            return false;
        }
        undo[saved].base = base;
        memcpy(undo[saved].old, set, sizeof(*set) * p->cache_ways);
        ++*used;
    }
    *hit = false;
    for (unsigned way = 0; way < p->cache_ways; way++) {
        if (set[way].valid && set[way].tag == number / p->cache_sets) {
            victim = way;
            *hit = true;
            break;
        }
        if (!set[way].valid && !invalid) {
            victim = way;
            invalid = true;
        } else if (!invalid && set[way].rank > set[victim].rank) {
            victim = way;
        }
    }
    rank = set[victim].valid ? set[victim].rank : p->cache_ways;
    for (unsigned way = 0; way < p->cache_ways; way++) {
        if (way != victim && set[way].valid && set[way].rank < rank) {
            ++set[way].rank;
        }
    }
    set[victim].valid = true;
    set[victim].tag = number / p->cache_sets;
    set[victim].rank = 0;
    return true;
}

static bool access_cost(Esp32TimingModel *m, Esp32TimingCore *c,
    const Esp32TimingAccess *a, uint64_t at, uint64_t banks[],
    CacheUndo undo[4], unsigned *used, uint64_t *extra, uint64_t *blocking)
{
    const Esp32TimingRegionCost *r;
    uint64_t penalty = 0, block = 0;

    *extra = *blocking = 0;
    if (!a->present) {
        return true;
    }
    r = &m->profile->region[a->region];
    if (!add(&c->accesses, 1)) {
        return false;
    }
    if (r->cached) {
        uint64_t first = a->physical_address / m->profile->cache_line_bytes;
        uint64_t last = (a->physical_address + a->bytes - 1) /
                        m->profile->cache_line_bytes;
        for (uint64_t line = first; ; line++) {
            bool hit;
            if (!cache_touch(m, m->instruction.core,
                    line * m->profile->cache_line_bytes, undo, used, &hit) ||
                !add(hit ? &c->cache_hits : &c->cache_misses, 1) ||
                !add(&penalty, hit ? r->hit_extra_cycles : r->miss_extra_cycles)) {
                return false;
            }
            if (line == last) {
                break;
            }
        }
    } else if (!add(&penalty, r->hit_extra_cycles)) {
        return false;
    }
    if (m->profile->bank_serial && a->bank != ESP32_TIMING_NO_BANK) {
        uint64_t request = at, wait;
        if (!add(&request, penalty)) {
            return false;
        }
        wait = banks[a->bank] > request ? banks[a->bank] - request : 0;
        if (!add(&penalty, wait) || !add(&c->bank_wait, wait) ||
            !add(&request, wait) || !add(&request, r->bank_service_cycles)) {
            return false;
        }
        banks[a->bank] = request;
    }
    if (r->block_issue) {
        block = penalty;
    }
    *extra = penalty;
    *blocking = block;
    return true;
}

Esp32TimingResult esp32_timing_finish(Esp32TimingModel *m,
    Esp32TimingOutcome outcome)
{
    Esp32TimingCore c;
    const Esp32TimingInstruction *i;
    const Esp32TimingOpCost *op;
    uint64_t banks[ESP32_TIMING_BANKS], start, fetch, data = 0, ignored;
    uint64_t block = 0, issue_end, result_end, unit_end;
    CacheUndo undo[4];
    unsigned used = 0;

    if (!m) {
        return ESP32_TIMING_INVALID;
    }
    if (m->mode == ESP32_TIMING_FAST) {
        return ESP32_TIMING_DISABLED;
    }
    if (m->error) {
        return m->error;
    }
    if (!m->pending || (unsigned)outcome > ESP32_TIMING_FAULT_AFTER_DATA) {
        return ESP32_TIMING_INVALID;
    }
    if (outcome != ESP32_TIMING_RETIRED && !m->profile->fault_cost_covered) {
        m->pending = false;
        m->error = ESP32_TIMING_UNKNOWN;
        if (!add(&m->unknown_events, 1)) {
            m->error = ESP32_TIMING_OVERFLOW;
        }
        return m->error;
    }
    i = &m->instruction;
    op = &m->profile->op[i->op];
    c = m->core[i->core];
    memcpy(banks, m->bank_ready, sizeof(banks));
    start = c.next_issue;
    if (!access_cost(m, &c, &i->fetch, start, banks, undo, &used, &fetch, &ignored) ||
        !add(&start, fetch)) {
        goto overflow;
    }
    result_end = start;
    for (unsigned reg = 0; reg < ESP32_TIMING_REGS; reg++) {
        if (((i->read_regs | i->write_regs) >> reg) & 1) {
            start = larger(start, c.ready[reg]);
        }
    }
    start = larger(start, c.unit_ready[op->unit]);
    if (!add(&c.dependency_wait, start - result_end) ||
        !add(&c.attempted, 1)) {
        goto overflow;
    }
    if (outcome != ESP32_TIMING_FAULT_BEFORE_DATA &&
        !access_cost(m, &c, &i->data, start, banks, undo, &used, &data, &block)) {
        goto overflow;
    }
    if (outcome == ESP32_TIMING_RETIRED) {
        uint64_t branch = i->taken ? op->taken_extra_cycles : 0;
        issue_end = result_end = unit_end = start;
        if (!add(&issue_end, op->issue_cycles) || !add(&issue_end, block) ||
            !add(&issue_end, branch) || !add(&result_end, op->result_cycles) ||
            !add(&result_end, data) || !add(&result_end, branch) ||
            !add(&unit_end, op->unit_cycles) || !add(&unit_end, block) ||
            !add(&c.retired, 1)) {
            goto overflow;
        }
        for (unsigned reg = 0; reg < ESP32_TIMING_REGS; reg++) {
            if ((i->write_regs >> reg) & 1) {
                c.ready[reg] = result_end;
            }
        }
        c.next_issue = issue_end;
        c.unit_ready[op->unit] = unit_end;
        c.completion = larger(c.completion, larger(issue_end, result_end));
    } else {
        result_end = start;
        if (!add(&result_end, data) || !add(&result_end, m->profile->fault_cycles) ||
            !add(&c.faulted, 1)) {
            goto overflow;
        }
        c.completion = larger(c.completion, result_end);
        c.next_issue = c.completion; /* Explicit approximate flush policy. */
        c.unit_ready[op->unit] = larger(c.unit_ready[op->unit], c.completion);
        /* Faults never publish the instruction's destination readiness. */
    }
    m->core[i->core] = c;
    memcpy(m->bank_ready, banks, sizeof(banks));
    m->pending = false;
    return ESP32_TIMING_OK;

overflow:
    while (used) {
        --used;
        memcpy(m->lines + undo[used].base, undo[used].old,
               sizeof(*m->lines) * m->profile->cache_ways);
    }
    m->pending = false;
    m->error = ESP32_TIMING_OVERFLOW;
    return m->error;
}

Esp32TimingResult esp32_timing_flush(Esp32TimingModel *m, unsigned core)
{
    size_t count;
    if (!m || core >= ESP32_TIMING_CORES) {
        return ESP32_TIMING_INVALID;
    }
    if (m->mode == ESP32_TIMING_FAST) {
        return ESP32_TIMING_DISABLED;
    }
    if (m->error) {
        return m->error;
    }
    if (m->pending) {
        return ESP32_TIMING_PENDING;
    }
    count = (size_t)m->profile->cache_sets * m->profile->cache_ways;
    memset(m->lines + core * count, 0, count * sizeof(*m->lines));
    return ESP32_TIMING_OK;
}

Esp32TimingResult esp32_timing_clock_add(Esp32TimingClock *clock,
    uint64_t cycles, uint32_t hz)
{
    uint64_t factor, units, ns;
    unsigned rem;
    if (!clock || clock->twelfths >= 12) {
        return ESP32_TIMING_INVALID;
    }
    switch (hz) {
    case 40000000: factor = 300; break;
    case 80000000: factor = 150; break;
    case 160000000: factor = 75; break;
    case 240000000: factor = 50; break;
    default: return ESP32_TIMING_UNKNOWN;
    }
    ns = cycles / 12;
    if (ns > UINT64_MAX / factor) {
        return ESP32_TIMING_OVERFLOW;
    }
    ns *= factor;
    units = (cycles % 12) * factor + clock->twelfths;
    rem = (unsigned)(units % 12);
    if (!add(&ns, units / 12) || !add(&ns, clock->ns)) {
        return ESP32_TIMING_OVERFLOW;
    }
    clock->ns = ns;
    clock->twelfths = rem;
    return ESP32_TIMING_OK;
}

Esp32TimingResult esp32_timing_core_at(Esp32TimingModel *m, unsigned core,
    uint64_t logical_cycle)
{
    if (!m || core >= ESP32_TIMING_CORES) {
        return ESP32_TIMING_INVALID;
    }
    if (m->mode == ESP32_TIMING_FAST) {
        return ESP32_TIMING_DISABLED;
    }
    if (m->error) {
        return m->error;
    }
    if (m->pending) {
        return ESP32_TIMING_PENDING;
    }
    m->core[core].next_issue = larger(m->core[core].next_issue, logical_cycle);
    return ESP32_TIMING_OK;
}

uint64_t esp32_timing_completion(const Esp32TimingModel *m)
{
    return m ? larger(m->core[0].completion, m->core[1].completion) : 0;
}

Esp32TimingResult esp32_timing_next(const Esp32TimingModel *m,
    unsigned runnable_mask, uint64_t now, uint64_t device_event, uint64_t *next)
{
    uint64_t result = device_event;
    if (!m || !next || runnable_mask >= (1u << ESP32_TIMING_CORES) ||
        device_event < now) {
        return ESP32_TIMING_INVALID;
    }
    if (m->mode == ESP32_TIMING_FAST) {
        return ESP32_TIMING_DISABLED;
    }
    if (m->error) {
        return m->error;
    }
    if (m->pending) {
        return ESP32_TIMING_PENDING;
    }
    for (unsigned core = 0; core < ESP32_TIMING_CORES; core++) {
        if ((runnable_mask >> core) & 1) {
            uint64_t ready = larger(now, m->core[core].next_issue);
            result = ready < result ? ready : result;
        }
    }
    *next = result;
    return ESP32_TIMING_OK;
}
