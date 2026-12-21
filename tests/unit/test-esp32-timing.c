/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "hw/xtensa/esp32_timing.h"
#include <assert.h>
#include <stdio.h>

/* Every timing value below is SYNTHETIC test data, not a silicon claim. */
static Esp32TimingProfile synthetic(void)
{
    Esp32TimingProfile p = {
        .schema = ESP32_TIMING_SCHEMA,
        .id = "synthetic-accounting-fixture-v1",
        .source_kind = "synthetic",
        .calibration_required = true,
        .bank_serial = true,
        .fault_cost_covered = true,
        .fault_cycles = 3,
        .cache_sets = 2, .cache_ways = 2, .cache_line_bytes = 32,
    };
    for (unsigned i = 0; i < ESP32_TIMING_CLASSES; i++) {
        p.op[i] = (Esp32TimingOpCost) {
            .covered = true, .unit = i, .issue_cycles = 1,
            .result_cycles = 1, .unit_cycles = 1,
        };
    }
    p.op[ESP32_TIMING_LOAD].result_cycles = 2;
    p.op[ESP32_TIMING_STORE].unit = ESP32_TIMING_LOAD;
    p.op[ESP32_TIMING_BRANCH].taken_extra_cycles = 3;
    for (unsigned r = 0; r < ESP32_TIMING_REGIONS; r++) {
        p.region[r] = (Esp32TimingRegionCost) {
            .covered = true, .bank_service_cycles = 1,
        };
    }
    p.region[ESP32_TIMING_FLASH].cached = true;
    p.region[ESP32_TIMING_FLASH].block_issue = true;
    p.region[ESP32_TIMING_FLASH].miss_extra_cycles = 5;
    return p;
}

static void init(Esp32TimingModel *m, Esp32TimingProfile *p,
                 Esp32TimingLine lines[8])
{
    assert(esp32_timing_init(m, ESP32_TIMING_ACCOUNT_ONLY, p, lines, 8) ==
           ESP32_TIMING_OK);
}

static Esp32TimingInstruction instruction(unsigned core, unsigned op)
{
    return (Esp32TimingInstruction) { .core = core, .op = op };
}

static Esp32TimingAccess timing_access(unsigned region, uint64_t address)
{
    return (Esp32TimingAccess) {
        .present = true, .region = region, .physical_address = address,
        .bytes = 4, .bank = ESP32_TIMING_NO_BANK,
    };
}

static void step(Esp32TimingModel *m, Esp32TimingInstruction i,
                 Esp32TimingOutcome outcome)
{
    assert(esp32_timing_begin(m, &i) == ESP32_TIMING_OK);
    assert(esp32_timing_finish(m, outcome) == ESP32_TIMING_OK);
}

static void fast_separation(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8], before[8];
    Esp32TimingInstruction i = instruction(0, ESP32_TIMING_ALU);
    uint64_t next = 99;
    memset(lines, 0x5a, sizeof(lines));
    memcpy(before, lines, sizeof(lines));
    assert(esp32_timing_init(&m, ESP32_TIMING_FAST, NULL, lines, 8) ==
           ESP32_TIMING_DISABLED);
    assert(esp32_timing_begin(&m, &i) == ESP32_TIMING_DISABLED);
    assert(esp32_timing_finish(&m, ESP32_TIMING_RETIRED) == ESP32_TIMING_DISABLED);
    assert(esp32_timing_flush(&m, 0) == ESP32_TIMING_DISABLED);
    assert(esp32_timing_core_at(&m, 0, 50) == ESP32_TIMING_DISABLED);
    assert(esp32_timing_next(&m, 0, 0, 50, &next) == ESP32_TIMING_DISABLED);
    assert(next == 99 && esp32_timing_completion(&m) == 0);
    assert(!memcmp(before, lines, sizeof(lines)));
}

static void invalid_profiles(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    p.schema++;
    assert(esp32_timing_init(&m, ESP32_TIMING_ACCOUNT_ONLY, &p, lines, 8) ==
           ESP32_TIMING_INVALID);
    p = synthetic(); p.calibration_required = false;
    assert(esp32_timing_init(&m, ESP32_TIMING_ACCOUNT_ONLY, &p, lines, 8) ==
           ESP32_TIMING_INVALID);
    p = synthetic(); p.source_kind = "silicon-certified";
    assert(esp32_timing_init(&m, ESP32_TIMING_ACCOUNT_ONLY, &p, lines, 8) ==
           ESP32_TIMING_INVALID);
    p = synthetic(); p.cache_sets = 3;
    assert(esp32_timing_init(&m, ESP32_TIMING_ACCOUNT_ONLY, &p, lines, 8) ==
           ESP32_TIMING_INVALID);
    p = synthetic(); p.op[0].unit = ESP32_TIMING_CLASSES;
    assert(esp32_timing_init(&m, ESP32_TIMING_ACCOUNT_ONLY, &p, lines, 8) ==
           ESP32_TIMING_INVALID);
    p = synthetic();
    assert(esp32_timing_init(&m, ESP32_TIMING_ACCOUNT_ONLY, &p, lines, 7) ==
           ESP32_TIMING_INVALID);
}

static void unknown_costs(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    Esp32TimingInstruction i = instruction(0, ESP32_TIMING_DIV);
    p.op[ESP32_TIMING_DIV].covered = false;
    init(&m, &p, lines);
    assert(esp32_timing_begin(&m, &i) == ESP32_TIMING_UNKNOWN);
    assert(m.unknown_events == 1 && m.core[0].attempted == 0);
    assert(esp32_timing_completion(&m) == 0 && !m.pending);
    p = synthetic(); p.region[ESP32_TIMING_RTC].covered = false;
    init(&m, &p, lines); i.data = timing_access(ESP32_TIMING_RTC, 0);
    assert(esp32_timing_begin(&m, &i) == ESP32_TIMING_UNKNOWN);
    assert(m.unknown_events == 1 && m.core[0].accesses == 0);
}

static void invalid_events_and_pending(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    Esp32TimingInstruction i = instruction(2, ESP32_TIMING_ALU);
    init(&m, &p, lines);
    assert(esp32_timing_begin(&m, &i) == ESP32_TIMING_INVALID);
    i.core = 0; i.data = timing_access(ESP32_TIMING_SRAM, UINT64_MAX);
    assert(esp32_timing_begin(&m, &i) == ESP32_TIMING_INVALID);
    i.data = timing_access(ESP32_TIMING_SRAM, 32767); i.data.bank = 0;
    assert(esp32_timing_begin(&m, &i) == ESP32_TIMING_INVALID);
    i = instruction(0, ESP32_TIMING_ALU);
    assert(esp32_timing_finish(&m, ESP32_TIMING_RETIRED) == ESP32_TIMING_INVALID);
    assert(esp32_timing_begin(&m, &i) == ESP32_TIMING_OK);
    assert(esp32_timing_begin(&m, &i) == ESP32_TIMING_PENDING);
    assert(esp32_timing_flush(&m, 0) == ESP32_TIMING_PENDING);
    assert(esp32_timing_finish(&m, (Esp32TimingOutcome)-1) == ESP32_TIMING_INVALID);
    assert(m.core[0].attempted == 0 && m.pending);
    assert(esp32_timing_finish(&m, ESP32_TIMING_RETIRED) == ESP32_TIMING_OK);
}

static void issue_and_readiness(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    Esp32TimingInstruction a = instruction(0, ESP32_TIMING_LOAD), b = a;
    a.write_regs = UINT64_C(1) << 1; b.write_regs = UINT64_C(1) << 2;
    init(&m, &p, lines); step(&m, a, ESP32_TIMING_RETIRED);
    step(&m, b, ESP32_TIMING_RETIRED);
    assert(m.core[0].next_issue == 2 && m.core[0].completion == 3);
    assert(m.core[0].ready[1] == 2 && m.core[0].ready[2] == 3);
    assert(m.core[0].dependency_wait == 0); /* Not 2 + 2 issue cycles. */
    init(&m, &p, lines); step(&m, a, ESP32_TIMING_RETIRED);
    b.op = ESP32_TIMING_ALU; b.read_regs = a.write_regs;
    step(&m, b, ESP32_TIMING_RETIRED);
    assert(m.core[0].next_issue == 3 && m.core[0].dependency_wait == 1);
}

static void shared_unit_and_waw(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    Esp32TimingInstruction a = instruction(0, ESP32_TIMING_LOAD);
    Esp32TimingInstruction b = instruction(0, ESP32_TIMING_STORE);
    p.op[ESP32_TIMING_LOAD].unit_cycles = 3;
    init(&m, &p, lines); step(&m, a, ESP32_TIMING_RETIRED);
    step(&m, b, ESP32_TIMING_RETIRED);
    assert(m.core[0].completion == 4 && m.core[0].dependency_wait == 2);
    p = synthetic(); p.op[ESP32_TIMING_LOAD].result_cycles = 5;
    a.write_regs = UINT64_C(1) << 1; b.op = ESP32_TIMING_ALU;
    b.write_regs = a.write_regs;
    init(&m, &p, lines); step(&m, a, ESP32_TIMING_RETIRED);
    step(&m, b, ESP32_TIMING_RETIRED);
    assert(m.core[0].ready[1] == 6 && m.core[0].dependency_wait == 4);
}

static void branches(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    Esp32TimingInstruction i = instruction(0, ESP32_TIMING_BRANCH);
    init(&m, &p, lines); step(&m, i, ESP32_TIMING_RETIRED);
    assert(m.core[0].completion == 1);
    init(&m, &p, lines); i.taken = true; step(&m, i, ESP32_TIMING_RETIRED);
    assert(m.core[0].completion == 4 && m.core[0].next_issue == 4);
}

static void cache_cold_warm_and_core_isolation(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    Esp32TimingInstruction i = instruction(0, ESP32_TIMING_LOAD);
    i.data = timing_access(ESP32_TIMING_FLASH, 0x1000);
    init(&m, &p, lines); step(&m, i, ESP32_TIMING_RETIRED);
    assert(m.core[0].completion == 7);
    step(&m, i, ESP32_TIMING_RETIRED);
    assert(m.core[0].completion == 8 && m.core[0].cache_hits == 1);
    i.core = 1; step(&m, i, ESP32_TIMING_RETIRED);
    assert(m.core[1].cache_misses == 1 && m.core[1].completion == 7);
    assert(esp32_timing_completion(&m) == 8);
}

static void cache_cross_line_and_shared_fetch(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    Esp32TimingInstruction i = instruction(0, ESP32_TIMING_LOAD);
    i.data = timing_access(ESP32_TIMING_FLASH, 31); i.data.bytes = 2;
    init(&m, &p, lines); step(&m, i, ESP32_TIMING_RETIRED);
    assert(m.core[0].cache_misses == 2 && m.core[0].completion == 12);
    init(&m, &p, lines); i.fetch = timing_access(ESP32_TIMING_FLASH, 0);
    i.fetch.bytes = 3; i.data = timing_access(ESP32_TIMING_FLASH, 0);
    step(&m, i, ESP32_TIMING_RETIRED);
    assert(m.core[0].cache_misses == 1 && m.core[0].cache_hits == 1);
    assert(m.core[0].accesses == 2 && m.core[0].completion == 7);
}

static void cache_lru_and_flush(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    Esp32TimingInstruction i = instruction(0, ESP32_TIMING_LOAD);
    const uint64_t address[] = {0, 64, 0, 128, 64};
    init(&m, &p, lines);
    for (unsigned n = 0; n < sizeof(address) / sizeof(address[0]); n++) {
        i.data = timing_access(ESP32_TIMING_FLASH, address[n]);
        step(&m, i, ESP32_TIMING_RETIRED);
    }
    assert(m.core[0].cache_hits == 1 && m.core[0].cache_misses == 4);
    i.core = 1; step(&m, i, ESP32_TIMING_RETIRED);
    assert(esp32_timing_flush(&m, 0) == ESP32_TIMING_OK);
    step(&m, i, ESP32_TIMING_RETIRED);
    assert(m.core[1].cache_hits == 1 && m.core[1].cache_misses == 1);
    i.core = 0; step(&m, i, ESP32_TIMING_RETIRED);
    assert(m.core[0].cache_misses == 5);
}

static void fault_before_and_after_data(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    Esp32TimingInstruction i = instruction(0, ESP32_TIMING_LOAD);
    i.fetch = timing_access(ESP32_TIMING_FLASH, 0); i.fetch.bytes = 3;
    i.data = timing_access(ESP32_TIMING_FLASH, 64); i.write_regs = UINT64_C(1) << 1;
    init(&m, &p, lines); step(&m, i, ESP32_TIMING_FAULT_BEFORE_DATA);
    assert(m.core[0].attempted == 1 && m.core[0].retired == 0);
    assert(m.core[0].faulted == 1 && m.core[0].ready[1] == 0);
    assert(m.core[0].accesses == 1 && m.core[0].cache_misses == 1);
    assert(m.core[0].completion == 8);
    init(&m, &p, lines); step(&m, i, ESP32_TIMING_FAULT_AFTER_DATA);
    assert(m.core[0].accesses == 2 && m.core[0].cache_misses == 2);
    assert(m.core[0].completion == 13 && m.core[0].ready[1] == 0);
}

static void partial_tb_and_unknown_fault(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    Esp32TimingInstruction i = instruction(0, ESP32_TIMING_ALU);
    init(&m, &p, lines); step(&m, i, ESP32_TIMING_RETIRED);
    step(&m, i, ESP32_TIMING_RETIRED);
    i.op = ESP32_TIMING_LOAD; step(&m, i, ESP32_TIMING_FAULT_BEFORE_DATA);
    /* A five-instruction TB plan executes only this prefix; two never run. */
    assert(m.core[0].attempted == 3 && m.core[0].retired == 2);
    assert(m.core[0].faulted == 1 && m.core[0].completion == 5);
    p.fault_cost_covered = false; init(&m, &p, lines);
    assert(esp32_timing_begin(&m, &i) == ESP32_TIMING_OK);
    assert(esp32_timing_finish(&m, ESP32_TIMING_FAULT_BEFORE_DATA) == ESP32_TIMING_UNKNOWN);
    assert(m.unknown_events == 1 && m.core[0].attempted == 0);
}

static void overflow_atomicity(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8], before[8];
    Esp32TimingCore core;
    Esp32TimingProfile p = synthetic();
    Esp32TimingInstruction i = instruction(0, ESP32_TIMING_LOAD);
    i.data = timing_access(ESP32_TIMING_FLASH, 0);
    init(&m, &p, lines); m.core[0].next_issue = UINT64_MAX;
    memcpy(&core, &m.core[0], sizeof(core)); memcpy(before, lines, sizeof(lines));
    assert(esp32_timing_begin(&m, &i) == ESP32_TIMING_OK);
    assert(esp32_timing_finish(&m, ESP32_TIMING_RETIRED) == ESP32_TIMING_OVERFLOW);
    assert(!memcmp(&core, &m.core[0], sizeof(core)));
    assert(!memcmp(before, lines, sizeof(lines)) && !m.pending);
    init(&m, &p, lines); m.core[0].retired = UINT64_MAX;
    memcpy(&core, &m.core[0], sizeof(core));
    assert(esp32_timing_begin(&m, &i) == ESP32_TIMING_OK);
    assert(esp32_timing_finish(&m, ESP32_TIMING_RETIRED) == ESP32_TIMING_OVERFLOW);
    assert(!memcmp(&core, &m.core[0], sizeof(core)));
    init(&m, &p, lines); p.op[i.op].covered = false;
    m.unknown_events = UINT64_MAX;
    assert(esp32_timing_begin(&m, &i) == ESP32_TIMING_OVERFLOW);
    assert(m.unknown_events == UINT64_MAX && m.core[0].attempted == 0);
}

static void rational_clock_and_overflow(void)
{
    Esp32TimingClock a = {0}, b = {0}, before;
    assert(esp32_timing_clock_add(&a, 1, 160000000) == ESP32_TIMING_OK);
    assert(esp32_timing_clock_add(&a, 1, 80000000) == ESP32_TIMING_OK);
    assert(esp32_timing_clock_add(&a, 1, 240000000) == ESP32_TIMING_OK);
    assert(a.ns == 22 && a.twelfths == 11);
    a = (Esp32TimingClock){0};
    for (unsigned i = 0; i < 6; i++) {
        assert(esp32_timing_clock_add(&a, 1, 240000000) == ESP32_TIMING_OK);
    }
    assert(esp32_timing_clock_add(&b, 6, 240000000) == ESP32_TIMING_OK);
    assert(a.ns == 25 && a.twelfths == 0 && a.ns == b.ns);
    a = (Esp32TimingClock){0};
    assert(esp32_timing_clock_add(&a, UINT64_MAX / 25, 40000000) == ESP32_TIMING_OK);
    assert(a.ns == (UINT64_MAX / 25) * 25 && a.twelfths == 0);
    before = a;
    assert(esp32_timing_clock_add(&a, UINT64_MAX, 40000000) == ESP32_TIMING_OVERFLOW);
    assert(a.ns == before.ns && a.twelfths == before.twelfths);
    assert(esp32_timing_clock_add(&a, 1, 123) == ESP32_TIMING_UNKNOWN);
    assert(a.ns == before.ns && a.twelfths == before.twelfths);
    a = (Esp32TimingClock){.ns = UINT64_MAX}; before = a;
    assert(esp32_timing_clock_add(&a, 1, 240000000) == ESP32_TIMING_OVERFLOW);
    assert(a.ns == before.ns && a.twelfths == before.twelfths);
}

static void smp_overlap_and_next_event(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    uint64_t next;
    init(&m, &p, lines);
    for (unsigned c = 0; c < 2; c++) {
        for (unsigned n = 0; n < 100; n++) {
            step(&m, instruction(c, ESP32_TIMING_ALU), ESP32_TIMING_RETIRED);
        }
    }
    assert(esp32_timing_completion(&m) == 100); /* Not 100 + 100. */
    assert(m.core[0].retired + m.core[1].retired == 200);
    assert(esp32_timing_next(&m, 3, 0, 150, &next) == ESP32_TIMING_OK && next == 100);
    assert(esp32_timing_next(&m, 0, 100, 125, &next) == ESP32_TIMING_OK && next == 125);
    assert(esp32_timing_next(&m, 0, 100, ESP32_TIMING_NO_EVENT, &next) == ESP32_TIMING_OK);
    assert(next == ESP32_TIMING_NO_EVENT);
    assert(esp32_timing_next(&m, 3, 100, 99, &next) == ESP32_TIMING_INVALID);
    assert(esp32_timing_core_at(&m, 1, 125) == ESP32_TIMING_OK);
    step(&m, instruction(1, ESP32_TIMING_ALU), ESP32_TIMING_RETIRED);
    assert(m.core[1].completion == 126); /* Wake at logical time, not cycle zero. */
}

static void region_and_bank_policies(void)
{
    Esp32TimingModel m;
    Esp32TimingLine lines[8];
    Esp32TimingProfile p = synthetic();
    Esp32TimingInstruction a = instruction(0, ESP32_TIMING_LOAD), b = a;
    p.op[ESP32_TIMING_LOAD].result_cycles = 4;
    p.region[ESP32_TIMING_SRAM].bank_service_cycles = 4;
    a.data = timing_access(ESP32_TIMING_SRAM, 0); a.data.bank = 0;
    b.core = 1; b.data = a.data; b.data.bank = 1;
    b.data.physical_address = 32768;
    init(&m, &p, lines); step(&m, a, ESP32_TIMING_RETIRED); step(&m, b, ESP32_TIMING_RETIRED);
    assert(esp32_timing_completion(&m) == 4 && m.core[1].bank_wait == 0);
    b.data.bank = 0; b.data.physical_address = 0;
    init(&m, &p, lines); step(&m, a, ESP32_TIMING_RETIRED); step(&m, b, ESP32_TIMING_RETIRED);
    assert(esp32_timing_completion(&m) == 8 && m.core[1].bank_wait == 4);
    p.bank_serial = false;
    init(&m, &p, lines); step(&m, a, ESP32_TIMING_RETIRED); step(&m, b, ESP32_TIMING_RETIRED);
    assert(esp32_timing_completion(&m) == 4 && m.core[1].bank_wait == 0);
    p = synthetic(); p.region[ESP32_TIMING_RTC].hit_extra_cycles = 7;
    p.region[ESP32_TIMING_RTC].block_issue = true;
    a.data = timing_access(ESP32_TIMING_RTC, 0);
    init(&m, &p, lines); step(&m, a, ESP32_TIMING_RETIRED);
    assert(m.core[0].completion == 9 && m.core[0].next_issue == 8);
    assert(!m.core[0].cache_hits && !m.core[0].cache_misses);
}

int main(void)
{
    static const struct { const char *name; void (*run)(void); } tests[] = {
        {"fast_separation", fast_separation},
        {"invalid_profiles", invalid_profiles},
        {"unknown_costs", unknown_costs},
        {"invalid_events_and_pending", invalid_events_and_pending},
        {"issue_and_readiness", issue_and_readiness},
        {"shared_unit_and_waw", shared_unit_and_waw},
        {"branches", branches},
        {"cache_cold_warm_and_core_isolation", cache_cold_warm_and_core_isolation},
        {"cache_cross_line_and_shared_fetch", cache_cross_line_and_shared_fetch},
        {"cache_lru_and_flush", cache_lru_and_flush},
        {"fault_before_and_after_data", fault_before_and_after_data},
        {"partial_tb_and_unknown_fault", partial_tb_and_unknown_fault},
        {"overflow_atomicity", overflow_atomicity},
        {"rational_clock_and_overflow", rational_clock_and_overflow},
        {"smp_overlap_and_next_event", smp_overlap_and_next_event},
        {"region_and_bank_policies", region_and_bank_policies},
    };
    setvbuf(stdout, NULL, _IONBF, 0);
    unsigned count = sizeof(tests) / sizeof(tests[0]);
    printf("TAP version 13\n1..%u\n", count);
    for (unsigned n = 0; n < count; n++) {
        tests[n].run();
        printf("ok %u - %s\n", n + 1, tests[n].name);
    }
    return 0;
}
