/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Experimental classic ESP32 clock. Only the coordinator advances time. */
#include "qemu/osdep.h"
#include "cpu.h"
#include "exec/exec-all.h"
#include "exec/helper-proto.h"
#include "qemu/atomic.h"
#include "qemu/error-report.h"
#include "qemu/host-utils.h"
#include "qemu/main-loop.h"
#include "qemu/timer.h"
#include "accel/tcg/tcg-accel-ops.h"
#include "hw/xtensa/esp32_cycles.h"

typedef struct CycleCore {
    Esp32TimingModel model;
    Esp32TimingLine lines[ESP32_TIMING_CORES];
    uint32_t sequential_pc;
    bool fault;
    const uint8_t *rom;
    uint32_t base, size;
    uint32_t expected_pc;
    unsigned limit;
} CycleCore;

bool esp32_cycles_enabled;
bool esp32_cycles_realtime;
static uint64_t paired;
/* BQL protected. No worker parks within cpu_exec_start/end. */
static bool dispatched;
static CycleCore cores[ESP32_TIMING_CORES];
static Esp32TimingClock elapsed;
static uint64_t ticks;
static int64_t published_ns;
/* One cycle of service per 32 KiB DRAM bank. Only the serial path uses it. */
static uint64_t available[ESP32_TIMING_BANKS];

#define COST(kind, issue, latency, taken) \
    [ESP32_TIMING_##kind] = { true, ESP32_TIMING_##kind, issue, latency, \
                              issue, taken }

static const Esp32TimingProfile profile = {
    .schema = ESP32_TIMING_SCHEMA,
    .id = "lx6-estimate-v1",
    .source_kind = "estimate",
    .calibration_required = true,
    .fault_cost_covered = true,
    .fault_cycles = 3,
    .cache_sets = 1, .cache_ways = 1, .cache_line_bytes = 32,
    .op = {
        COST(ALU, 1, 1, 0), COST(LOAD, 1, 2, 0), COST(STORE, 1, 1, 0),
        COST(BRANCH, 1, 1, 2), COST(CALL, 1, 1, 2), COST(MUL, 1, 2, 0),
        COST(DIV, 8, 8, 0), COST(BARRIER, 2, 2, 0), COST(FPU, 2, 2, 0),
        COST(SYSTEM, 1, 1, 0),
    },
    /* Flat fetch and internal RAM, no speculative cache fills. */
    .region = {
        [ESP32_TIMING_ROM] = { .covered = true },
        [ESP32_TIMING_SRAM] = { .covered = true },
        [ESP32_TIMING_MMIO] = {
            .covered = true, .block_issue = true, .hit_extra_cycles = 2,
        },
    },
};

static void checked(Esp32TimingResult status)
{
    if (unlikely(status != ESP32_TIMING_OK)) {
        error_report("ESP32 cycle accounting failed (%u)", status);
        exit(1);
    }
}

static void reset_core(CycleCore *s)
{
    checked(esp32_timing_init(&s->model, ESP32_TIMING_ACCOUNT_ONLY,
                              &profile, s->lines, ARRAY_SIZE(s->lines)));
    s->fault = false;
}

void esp32_cycles_reset(CPUState *cpu)
{
    reset_core(&cores[cpu->cpu_index]);
}

void esp32_cycles_init(Object *machine)
{
    object_property_add_uint64_ptr(machine, "cycle-paired-insns",
                                   &paired, OBJ_PROP_FLAG_READ);
    object_property_add_uint64_ptr(machine, "cycle-ticks",
                                   &ticks, OBJ_PROP_FLAG_READ);
    object_property_add_uint64_ptr(machine, "cycle-ns",
                                   &elapsed.ns, OBJ_PROP_FLAG_READ);
    for (unsigned i = 0; i < ARRAY_SIZE(cores); i++) {
        reset_core(&cores[i]);
    }
}

void esp32_cycles_set_rom(unsigned index, const uint8_t *rom,
                          uint32_t base, uint32_t size)
{
    cores[index].rom = rom;
    cores[index].base = base;
    cores[index].size = size;
}

unsigned esp32_cycles_limit(CPUState *cpu)
{
    return cores[cpu->cpu_index].limit;
}

int64_t esp32_cycles_ns(void)
{
    return qatomic_read_i64(&published_ns);
}

uint64_t esp32_cycles_ticks(void)
{
    return ticks;
}

int64_t esp32_cycles_compare(uint64_t delta, uint64_t hz)
{
    Esp32TimingClock deadline = elapsed;

    checked(esp32_timing_clock_add(&deadline, delta, hz));
    /* Both the deadline and the published time use the same absolute floor.
     * Consecutive CPU edges are at least four integer nanoseconds apart. */
    return deadline.ns;
}

static void advance(uint64_t count, uint32_t hz)
{
    checked(esp32_timing_clock_add(&elapsed, count, hz));
    if (elapsed.ns > INT64_MAX || count > UINT64_MAX - ticks) {
        checked(ESP32_TIMING_OVERFLOW);
    }
    ticks += count;
    qatomic_set_i64(&published_ns, elapsed.ns);
}

/* First CPU edge at or beyond the integer deadline. Bound idle leaps so
 * multiplication stays exact even when a device uses INT64_MAX. */
static uint64_t until_event(int64_t ns, uint32_t hz)
{
    uint64_t period = 12000000000ULL / hz;
    uint64_t units = MIN(ns, NANOSECONDS_PER_SECOND) * 12;

    return DIV_ROUND_UP(units - elapsed.twelfths, period);
}

/* One transaction per CPU, no shared mutable scoreboard. */
static CycleCore *state(CPUXtensaState *env)
{
    return &cores[env_cpu(env)->cpu_index];
}

static void defer_issue(CPUXtensaState *env, uint32_t pc, uint64_t ready)
{
    Esp32TimingModel *m = &state(env)->model;

    m->pending = false;
    m->core[0].next_issue = ready;
    env->pc = pc;
    env_cpu(env)->exception_index = EXCP_INTERRUPT;
    cpu_loop_exit(env_cpu(env));
}

void HELPER(esp32_issue)(CPUXtensaState *env, uint32_t pc, uint32_t encoded,
                         uint32_t reads, uint32_t writes)
{
    CycleCore *s = state(env);
    Esp32TimingModel *m = &s->model;
    unsigned shift = (env->sregs[WINDOW_BASE] * 4) & 63;
    unsigned len = encoded & 255;
    Esp32TimingInstruction insn = {
        .op = encoded >> 8,
        .read_regs = rol64(reads, shift),
        .write_regs = rol64(writes, shift),
        .fetch = { true, ESP32_TIMING_ROM, pc, len, ESP32_TIMING_NO_BANK },
    };
    uint64_t regs = insn.read_regs | insn.write_regs;
    uint64_t at;

    if (s->limit > 1) {
        /* An earlier instruction in this grant completed normally. The last
         * instruction is committed only after the TB actually returned. */
        if (m->pending) {
            checked(esp32_timing_finish(m, ESP32_TIMING_RETIRED));
        }
        if (pc != s->expected_pc || insn.op != ESP32_TIMING_ALU ||
            (len != 2 && len != 3)) {
            defer_issue(env, pc, m->core[0].next_issue);
        }
        s->expected_pc += len;
    }
    at = m->core[0].next_issue;

    /* Stall before touching registers, counters or memory. */
    while (regs) {
        at = MAX(at, m->core[0].ready[ctz64(regs)]);
        regs &= regs - 1;
    }
    if (at != m->core[0].next_issue) {
        defer_issue(env, pc, at);
    }
    s->sequential_pc = pc + len;
    checked(esp32_timing_begin(m, &insn));
}

void HELPER(esp32_address)(CPUXtensaState *env, uint32_t addr, uint32_t size)
{
    Esp32TimingModel *m = &state(env)->model;
    Esp32TimingInstruction *insn = &m->instruction;
    bool io = (addr >= 0x3ff00000 && addr < 0x3ff80000) ||
              (addr >= 0x60000000 && addr < 0x60100000);

    if (addr >= 0x3ffae000 && addr < 0x40000000) {
        unsigned bank = (addr >> 15) & 15;

        if (available[bank] > ticks) {
            defer_issue(env, insn->fetch.physical_address, available[bank]);
        }
        available[bank] = ticks + 1;
    }
    insn->data = (Esp32TimingAccess) {
        true, io ? ESP32_TIMING_MMIO : ESP32_TIMING_SRAM,
        addr, size, ESP32_TIMING_NO_BANK,
    };
}

void esp32_cycles_exception(CPUState *cpu)
{
    CycleCore *s = &cores[cpu->cpu_index];

    /* WAITI can leave via EXCP_HLT or a plain exit with an IRQ ready. */
    if (cpu->exception_index >= 0 && cpu->exception_index < EXCP_INTERRUPT) {
        s->fault = true;
    }
}

static void execute(CPUState *cpu)
{
    CycleCore *s = &cores[cpu->cpu_index];
    Esp32TimingModel *m = &s->model;
    Esp32TimingInstruction *insn = &m->instruction;
    int ret;

    current_cpu = cpu;
    s->fault = false;
    s->expected_pc = cpu_env(cpu)->pc;
    checked(esp32_timing_core_at(m, 0, ticks));
    bql_unlock();
    ret = tcg_cpu_exec(cpu);
    if (ret == EXCP_ATOMIC) {
        /* The first attempt had no architectural effect. */
        m->pending = false;
        cpu_exec_step_atomic(cpu);
    }
    bql_lock();
    if (ret == EXCP_DEBUG) {
        cpu_handle_guest_debug(cpu);
    }
    if (s->fault && !m->pending) {
        /* Fetch or illegal decode, before the generated entry helper. */
        Esp32TimingInstruction fault = { .op = ESP32_TIMING_SYSTEM };

        checked(esp32_timing_begin(m, &fault));
    }
    if (m->pending) {
        Esp32TimingOutcome outcome = ESP32_TIMING_RETIRED;

        if (s->fault) {
            outcome = insn->data.present ? ESP32_TIMING_FAULT_AFTER_DATA :
                                           ESP32_TIMING_FAULT_BEFORE_DATA;
        }
        if (insn->op == ESP32_TIMING_BRANCH || insn->op == ESP32_TIMING_CALL) {
            insn->taken = cpu_env(cpu)->pc != s->sequential_pc;
        }
        checked(esp32_timing_finish(m, outcome));
    }
}

/* Use the same LX6 decoder as TCG. Only accept register operations with
 * one-cycle issue and latency, no special state, exceptions or control flow.
 * In particular, variable shifts depend on SAR and are not on this list. */
static bool local_alu(const char *name)
{
    static const char *const names[] = {
        "nop", "nop.n", "mov.n", "movi", "movi.n",
        "add", "add.n", "addi", "addi.n", "addmi", "addx2", "addx4", "addx8",
        "sub", "subx2", "subx4", "subx8", "abs", "neg", "and", "or", "xor",
        "min", "max", "minu", "maxu", "moveqz", "movnez", "movltz", "movgez",
        "slli", "srli", "srai", "extui",
    };

    for (unsigned i = 0; i < ARRAY_SIZE(names); i++) {
        if (!strcmp(name, names[i])) {
            return true;
        }
    }
    return false;
}

typedef struct CycleOp {
    uint32_t encoding;
    uint8_t len;
} CycleOp;

/* Only the coordinator touches this cache. Use instruction bytes, never a
 * bare guest PC, so reset, debugger writes and the two ROMs cannot alias. */
static CycleOp decode(CPUXtensaState *env, const uint8_t *p, unsigned bytes)
{
    static CycleOp cache[1024];
    xtensa_isa isa = env->config->isa;
    xtensa_insnbuf_word insn[MAX_INSNBUF_LENGTH], slot[MAX_INSNBUF_LENGTH];
    xtensa_format fmt;
    xtensa_opcode opc;
    unsigned len = xtensa_isa_length_from_chars(isa, p);
    uint32_t key;
    CycleOp *op;

    if (len > bytes || (len != 2 && len != 3)) {
        return (CycleOp) { 0 };
    }
    key = p[0] | (p[1] << 8) | (len == 3 ? p[2] << 16 : 0);
    op = &cache[(key * 0x9e3779b1u) >> 22];
    if (op->encoding == key) {
        return *op;
    }
    *op = (CycleOp) { .encoding = key };
    xtensa_insnbuf_from_chars(isa, insn, p, len);
    fmt = xtensa_format_decode(isa, insn);
    if (fmt == XTENSA_UNDEFINED || xtensa_format_num_slots(isa, fmt) != 1 ||
        xtensa_format_get_slot(isa, fmt, 0, insn, slot)) {
        return *op;
    }
    opc = xtensa_opcode_decode(isa, fmt, 0, slot);
    if (opc != XTENSA_UNDEFINED && env->config->opcode_ops[opc] &&
        local_alu(xtensa_opcode_name(isa, opc))) {
        op->len = len;
    }
    return *op;
}

static bool direct_access(CPUXtensaState *env, uint32_t addr, int type)
{
    uint32_t phys, size;
    unsigned access;

    return !xtensa_get_physical_addr(env, false, addr, type,
                                     xtensa_get_cring(env), &phys, &size,
                                     &access) && phys == addr;
}

/* Never read an arbitrary guest address for preflight. Even a debug read
 * can invoke MMIO. Limit each scan to one executable private ROM page. */
static unsigned private_prefix(CPUState *cpu, unsigned limit)
{
    CycleCore *s = &cores[cpu->cpu_index];
    CPUXtensaState *env = cpu_env(cpu);
    uint32_t off = env->pc - s->base;
    unsigned n, bytes;

    if (!s->rom || off >= s->size || s->model.core[0].completion > ticks ||
        cpu->singlestep_enabled || !QTAILQ_EMPTY(&cpu->breakpoints) ||
        !QTAILQ_EMPTY(&cpu->watchpoints) ||
        cpu->cflags_next_tb != -1 || qatomic_read(&cpu->interrupt_request) ||
        env->sregs[ICOUNTLEVEL] || env->sregs[IBREAKENABLE] ||
        !direct_access(env, env->pc, 2) ||
        (env->sregs[PS] & (PS_WOE | PS_EXCM)) == PS_WOE) {
        return 0;
    }
    bytes = MIN(s->size - off, TARGET_PAGE_SIZE - (env->pc & ~TARGET_PAGE_MASK));
    for (n = 0; n < limit && bytes >= 2; n++) {
        CycleOp op = decode(env, s->rom + off, bytes);

        if (!op.len || s->base + off + op.len == env->sregs[LEND]) {
            break;
        }
        off += op.len;
        bytes -= op.len;
    }
    return n;
}

static G_NORETURN void app_worker(CPUState *cpu)
{
    for (;;) {
        qemu_wait_io_event_common(cpu);
        if (dispatched) {
            if (cpu_can_run(cpu) && !cpu_thread_is_idle(cpu)) {
                execute(cpu);
            }
            dispatched = false;
            /* A stop or work kick during execution must not be lost when
             * this worker goes back to sleep. */
            qemu_wait_io_event_common(cpu);
        }
        qemu_cond_signal(first_cpu->halt_cond);
        qemu_cond_wait_bql(cpu->halt_cond);
    }
}

static void dispatch(CPUState *owner, CPUState *peer, bool pro, bool app,
                     unsigned limit)
{
    uint64_t before[2];
    bool threaded = app && qemu_tcg_mttcg_enabled();

    for (unsigned i = 0; i < 2; i++) {
        cores[i].limit = limit;
        before[i] = cores[i].model.core[0].retired;
    }
    if (threaded) {
        dispatched = true;
        qemu_cond_signal(peer->halt_cond);
    }
    if (pro) {
        execute(owner);
    }
    if (threaded) {
        while (dispatched) {
            qemu_cond_wait_bql(owner->halt_cond);
            qemu_wait_io_event_common(owner);
        }
    } else if (app) {
        execute(peer);
        current_cpu = owner;
    }
    if (pro && app) {
        paired += MIN(cores[0].model.core[0].retired - before[0],
                      cores[1].model.core[0].retired - before[1]);
    }
}

void esp32_cycles_run(CPUState *owner)
{
    CPUState *cpu;
    unsigned turn = 0;
    unsigned idle_events = 0;

    if (owner->cpu_index == 1) {
        app_worker(owner);
    }
    for (;;) {
        CPUState *selected = NULL;
        CPUState *peer;
        unsigned ready = 0;
        unsigned limit = 256;
        uint64_t next = UINT64_MAX;
        uint32_t hz;
        int64_t ns;

        CPU_FOREACH(cpu) {
            if (qemu_tcg_mttcg_enabled() && cpu != owner) {
                continue;
            }
            current_cpu = cpu;
            qemu_wait_io_event_common(cpu);
        }
        current_cpu = owner;
        if (!cpu_can_run(owner)) {
            qemu_cond_wait_bql(owner->halt_cond);
            continue;
        }
        ns = qemu_clock_deadline_ns_all(QEMU_CLOCK_VIRTUAL, QEMU_TIMER_ATTR_ALL);
        if (ns == 0) {
            if (!qemu_clock_run_timers(QEMU_CLOCK_VIRTUAL)) {
                /* A different AioContext owns a due callback. */
                qemu_clock_notify(QEMU_CLOCK_VIRTUAL);
                qemu_cond_timedwait_bql(owner->halt_cond, 1);
            }
            /* Both CPUs may be asleep with a periodic source still active.
             * Keep monitor stop and queued work responsive during idle leaps. */
            if (++idle_events == 64) {
                bql_unlock();
                bql_lock();
                idle_events = 0;
            }
            continue;
        }
        CPU_FOREACH(cpu) {
            CycleCore *s = &cores[cpu->cpu_index];
            uint64_t at = MAX(ticks, s->model.core[0].next_issue);

            if (!cpu_can_run(cpu) || cpu_thread_is_idle(cpu)) {
                continue;
            }
            if (at == ticks) {
                ready |= 1u << cpu->cpu_index;
            }
            if (at < next || (at == next && cpu->cpu_index == turn)) {
                selected = cpu;
                next = at;
            }
        }
        if (!selected && ns < 0 && !esp32_cycles_realtime) {
            qemu_cond_wait_bql(owner->halt_cond);
            continue;
        }
        hz = clock_get_hz(XTENSA_CPU(owner)->clock);
        if (ns > 0) {
            uint64_t until = until_event(ns, hz);

            next = MIN(next, ticks + until);
            limit = MIN(limit, until);
        }
        if (next != ticks) {
            if (esp32_cycles_realtime) {
                /* VIRTUAL_RT measures running host time, excluding VM stops.
                 * It may delay a grant, never supply cycles or skip events.
                 * Bound idle leaps to one millisecond and recheck after kicks. */
                int64_t ahead;

                next = MIN(next, ticks + hz / 1000);
                ahead = esp32_cycles_compare(next - ticks, hz) -
                        qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL_RT);
                if (ahead > 0) {
                    qemu_cond_timedwait_bql(owner->halt_cond, 1);
                    continue;
                }
            }
            advance(next - ticks, hz);
            continue;
        }
        peer = CPU_NEXT(owner);
        if (ready == 3 && limit > 1) {
            limit = private_prefix(owner, limit);
            limit = private_prefix(peer, limit);
            if (limit > 1) {
                dispatch(owner, peer, true, true, limit);
                idle_events = 0;
                continue;
            }
        }
        Esp32TimingCore *core = &cores[selected->cpu_index].model.core[0];
        uint64_t attempted = core->attempted;

        dispatch(owner, peer, selected == owner, selected == peer, 1);
        idle_events = 0;
        /* A kick before entry must not change the arbiter's tie break. */
        if (core->attempted != attempted) {
            turn = selected->cpu_index ^ 1;
        }
    }
}
