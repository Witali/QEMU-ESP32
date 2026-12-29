/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Experimental classic ESP32 clock. One scheduler owns time at a time. */
#include "qemu/osdep.h"
#include "cpu.h"
#include "exec/exec-all.h"
#include "exec/helper-proto.h"
#include "qemu/atomic.h"
#include "qemu/error-report.h"
#include "qemu/host-utils.h"
#include "qemu/main-loop.h"
#include "qemu/processor.h"
#include "qemu/timer.h"
#include "accel/tcg/tcg-accel-ops.h"
#include "hw/xtensa/esp32_cycles.h"
#include "exec/address-spaces.h"

typedef struct FlashInstruction {
    uint64_t generation;
    uint64_t request_id;
    uint64_t due_ns;
    uint32_t pc;
    unsigned fetched;
    unsigned loaded;
    bool active;
    bool waiting;
} FlashInstruction;

typedef struct FlashRun {
    Object *owner;
    Esp32FlashCache *model;
    uint64_t *generation;
    void *opaque;
    Esp32FlashResolver resolve;
    FlashInstruction instruction[ESP32_TIMING_CORES];
    uint64_t next_id;
} FlashRun;

/* No optional state allocation, lookup or new generated helpers when off. */
static FlashRun *flash;

/* Bit positions are cycles relative to the common clock at dispatch. */
typedef struct MemoryGrant {
    uint64_t issue;
    uint64_t access;
    uint64_t stores;
    uint64_t started;
    uint64_t accessed;
    uint64_t peer_access;
    uint64_t peer_stores;
    uint32_t addr;
    unsigned block, period;
} MemoryGrant;

typedef struct CycleCore {
    Esp32TimingModel model;
    Esp32TimingLine lines[ESP32_TIMING_CORES];
    uint32_t sequential_pc;
    bool fault;
    const uint8_t *rom;
    uint32_t base, size;
    uint32_t expected_pc;
    unsigned limit;
    uint64_t solo_end;
    bool retry_single;
    MemoryGrant grant;
} QEMU_ALIGNED(64) CycleCore;

bool esp32_cycles_enabled;
bool esp32_cycles_realtime;
static uint64_t paired;
static uint64_t memory_pairs;
static uint64_t ordered_groups;
static uint64_t interleaved_groups;
static uint64_t handoffs;
static uint64_t solo_insns;
static uint64_t solo_grants;

/* One writer per element during a dispatch. Keep polling off the lines
 * containing the register scoreboards and actual instruction masks. */
static struct {
    unsigned through;
} QEMU_ALIGNED(64) progress[ESP32_TIMING_CORES];
/* BQL protected. No worker parks within cpu_exec_start/end. */
static bool dispatched;
static CycleCore cores[ESP32_TIMING_CORES];
static Esp32TimingClock elapsed;
static uint64_t ticks;
static int64_t published_ns;
/* Only the coordinator updates reservations during paired execution. A
 * short TB on one core can leave holes before the peer's last access. */
typedef struct Bank {
    uint64_t base;
    uint64_t busy;
} Bank;

static Bank banks[ESP32_TIMING_BANKS];

static bool in_dram(uint32_t addr)
{
    return addr >= 0x3ffae000 && addr < 0x40000000;
}

static unsigned bank_index(uint32_t addr)
{
    return (addr >> 15) & 15;
}

static Bank *bank_now(uint32_t addr)
{
    Bank *bank = &banks[bank_index(addr)];
    uint64_t delta = ticks - bank->base;

    bank->busy = delta >= 64 ? 0 : bank->busy >> delta;
    bank->base = ticks;
    return bank;
}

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
    s->retry_single = false;
}

void esp32_cycles_reset(CPUState *cpu)
{
    reset_core(&cores[cpu->cpu_index]);
    if (flash) {
        memset(&flash->instruction[cpu->cpu_index], 0, sizeof(FlashInstruction));
        if (esp32_flash_cache_flush(flash->model,
                                   cpu->cpu_index) != ESP32_FLASH_CACHE_READY) {
            error_report("ESP32 Flash timing reset failed");
            exit(1);
        }
    }
}

void esp32_cycles_init_flash(Object *machine, Esp32FlashCache *model,
    uint64_t *generation, void *opaque, Esp32FlashResolver resolve)
{
    static const char *const hit_name[] = {
        "flash-cache-hits-pro", "flash-cache-hits-app",
    };
    static const char *const miss_name[] = {
        "flash-cache-misses-pro", "flash-cache-misses-app",
    };
    static const char *const wait_name[] = {
        "flash-cache-wait-ns-pro", "flash-cache-wait-ns-app",
    };
    if (flash || !model || !generation || !resolve) {
        error_report("Invalid ESP32 Flash timing initialization");
        exit(1);
    }
    flash = g_new0(FlashRun, 1);
    flash->owner = machine;
    flash->model = model;
    flash->generation = generation;
    flash->opaque = opaque;
    flash->resolve = resolve;
    for (unsigned i = 0; i < ESP32_TIMING_CORES; i++) {
        object_property_add_uint64_ptr(machine, hit_name[i], &model->hits[i],
                                       OBJ_PROP_FLAG_READ);
        object_property_add_uint64_ptr(machine, miss_name[i], &model->misses[i],
                                       OBJ_PROP_FLAG_READ);
        object_property_add_uint64_ptr(machine, wait_name[i], &model->wait_ns[i],
                                       OBJ_PROP_FLAG_READ);
    }
}

void esp32_cycles_free_flash(Object *owner)
{
    if (flash && flash->owner == owner) {
        g_clear_pointer(&flash, g_free);
    }
}

void esp32_cycles_init(Object *machine)
{
    object_property_add_uint64_ptr(machine, "cycle-paired-insns",
                                   &paired, OBJ_PROP_FLAG_READ);
    object_property_add_uint64_ptr(machine, "cycle-memory-pairs",
                                   &memory_pairs, OBJ_PROP_FLAG_READ);
    object_property_add_uint64_ptr(machine, "cycle-ordered-groups",
                                   &ordered_groups, OBJ_PROP_FLAG_READ);
    object_property_add_uint64_ptr(machine, "cycle-interleaved-groups",
                                   &interleaved_groups, OBJ_PROP_FLAG_READ);
    object_property_add_uint64_ptr(machine, "cycle-handoffs",
                                   &handoffs, OBJ_PROP_FLAG_READ);
    object_property_add_uint64_ptr(machine, "cycle-solo-insns",
                                   &solo_insns, OBJ_PROP_FLAG_READ);
    object_property_add_uint64_ptr(machine, "cycle-solo-grants",
                                   &solo_grants, OBJ_PROP_FLAG_READ);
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
    CycleCore *s = &cores[cpu->cpu_index];
    MemoryGrant *g = &s->grant;

    if (g->block) {
        unsigned left = ctpop64(g->issue & ~g->started);

        return MIN(left, g->block);
    }
    return s->limit;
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

static bool direct_access(CPUXtensaState *env, uint32_t addr, int type);

/* Pure translation/FlatView lookup, never a probe load or MMIO read. The
 * active MemoryRegion test excludes all on-chip overlays, including RTC RAM.
 */
static bool resolve_flash(CPUXtensaState *env, uint32_t addr, unsigned bytes,
                          int type, uint32_t *physical, unsigned *available)
{
    MemoryRegion *expected, *actual;
    hwaddr translated, length = bytes;

    if (!direct_access(env, addr, type) ||
        !flash->resolve(flash->opaque, env_cpu(env)->cpu_index,
                         addr, physical, available, &expected)) {
        return false;
    }
    actual = address_space_translate(env_cpu(env)->as, addr, &translated,
                                      &length, false, MEMTXATTRS_UNSPECIFIED);
    *available = MIN(*available, length);
    return actual == expected && *available;
}

static void flash_access(CPUXtensaState *env, uint32_t address, unsigned bytes,
                         bool fetch)
{
    unsigned core = env_cpu(env)->cpu_index;
    FlashInstruction *i = &flash->instruction[core];
    Esp32FlashCache *model = flash->model;
    unsigned *done = fetch ? &i->fetched : &i->loaded;
    uint32_t physical;
    unsigned available, offset = 0;

    if (!bytes || bytes > 8 || bytes - 1 > UINT32_MAX - address) {
        error_report("Invalid ESP32 Flash timing access width");
        exit(1);
    }
    /* Do not invent a successful fill for an invalid/disabled/denied access.
     * Check the complete access before reserving even its first segment. */
    while (offset < bytes) {
        if (!resolve_flash(env, address + offset, bytes - offset,
                            fetch ? 2 : 0, &physical, &available)) {
            *done = bytes;
            return;
        }
        offset += MIN(available, bytes - offset);
    }
    while (*done < bytes) {
        uint64_t due;
        Esp32FlashCacheResult result;

        if (!resolve_flash(env, address + *done, bytes - *done,
                            fetch ? 2 : 0, &physical, &available)) {
            error_report("ESP32 Flash mapping changed within an issue");
            exit(1);
        }
        available = MIN(available, bytes - *done);
        if (!i->request_id) {
            if (flash->next_id == UINT64_MAX) {
                error_report("ESP32 Flash timing request overflow");
                exit(1);
            }
            i->request_id = ++flash->next_id;
        }
        result = esp32_flash_cache_access(model, core, i->request_id,
                                           physical, available, elapsed.ns, &due);
        if (result == ESP32_FLASH_CACHE_WAIT) {
            uint64_t delta = until_event(due - elapsed.ns,
                                         clock_get_hz(env_archcpu(env)->clock));

            if (delta > UINT64_MAX - ticks) {
                error_report("ESP32 Flash timing issue overflow");
                exit(1);
            }
            i->due_ns = due;
            i->waiting = true;
            defer_issue(env, i->pc, ticks + delta);
        }
        if (result != ESP32_FLASH_CACHE_READY) {
            error_report("ESP32 Flash timing access failed (%u)", result);
            exit(1);
        }
        i->request_id = 0;
        i->waiting = false;
        *done += available;
    }
}

static void flash_fetch(CPUXtensaState *env, uint32_t pc, unsigned len)
{
    unsigned core = env_cpu(env)->cpu_index;
    FlashInstruction *i = &flash->instruction[core];
    uint64_t generation = flash->generation[core];

    if (!i->active || i->pc != pc || i->generation != generation) {
        *i = (FlashInstruction) {
            .pc = pc, .generation = generation, .active = true,
        };
    }
    flash_access(env, pc, len, true);
}

/* Recompute against the absolute service deadline at every coordinator turn.
 * A peer can change CPU Hz while this core waits; a one-time cycle conversion
 * would incorrectly stretch or shrink Flash service after that change. */
static void flash_ready_edge(CPUState *cpu)
{
    unsigned core = cpu->cpu_index;
    FlashInstruction *i = &flash->instruction[core];

    if (i->waiting) {
        uint64_t delta = 0;

        if (flash->model->pending[core].active &&
            i->due_ns > elapsed.ns) {
            delta = until_event(i->due_ns - elapsed.ns,
                                 clock_get_hz(XTENSA_CPU(cpu)->clock));
        }
        if (delta > UINT64_MAX - ticks) {
            error_report("ESP32 Flash timing deadline overflow");
            exit(1);
        }
        state(cpu_env(cpu))->model.core[0].next_issue = ticks + delta;
        if (!delta) {
            i->waiting = false;
        }
    }
}

/* The address helper precedes the actual TCG load/store. Publish only
 * after that instruction retired, including at a TB boundary. A slot is
 * encoded as its index plus one, leaving zero for an untouched word. */
static void publish_access(CycleCore *s)
{
    if (s->grant.peer_access && (s->grant.stores || s->grant.peer_stores) &&
        s->model.instruction.data.present) {
        qatomic_store_release(&progress[s - cores].through,
                              64 - clz64(s->grant.accessed));
    }
}

static bool word_ready(CycleCore *s, uint64_t slot)
{
    /* Two loads can overlap. A store follows every earlier access and
     * a load must see every earlier store. Bank slots are still distinct. */
    MemoryGrant *g = &s->grant;
    uint64_t conflicts = (slot & g->stores) ? g->peer_access : g->peer_stores;
    uint64_t earlier = conflicts & (slot - 1);

    if (earlier) {
        unsigned needed = 64 - clz64(earlier);
        unsigned *peer = &progress[(s - cores) ^ 1].through;

        /* A peer can leave its TB early or be descheduled. Never park a
         * vCPU in cpu_exec or make forward progress depend on a spin. */
        for (unsigned i = 0; i < 1024; ++i) {
            if (qatomic_load_acquire(peer) >= needed) {
                return true;
            }
            cpu_relax();
        }
        return false;
    }
    return true;
}

/* Only the first instruction in a solo dispatch can observe the shared
 * clock or change the set of runnable cores. Retry at its own issue edge. */
static void synchronize_issue(CPUXtensaState *env, uint32_t pc)
{
    CycleCore *s = state(env);
    uint64_t at = s->model.core[0].next_issue;

    if (at != ticks) {
        defer_issue(env, pc, at);
    }
    s->solo_end = ticks + 1;
}

/* The solo issue helper has checked the operand scoreboard, and the
 * address helper has already handled DRAM reservations. For unpenalized
 * regions update just the touched registers instead of copying the whole
 * transactional core and bank state. Retain the full path for faults,
 * profile changes, resource stalls and overflow checking. */
static inline void retire_solo(CycleCore *s)
{
    Esp32TimingModel *m = &s->model;
    Esp32TimingInstruction *i = &m->instruction;
    Esp32TimingCore *c = &m->core[0];
    const Esp32TimingOpCost *op = &profile.op[i->op];
    uint64_t at = c->next_issue;
    uint64_t writes = i->write_regs;
    uint64_t branch = i->taken ? op->taken_extra_cycles : 0;
    uint64_t ready = at + op->result_cycles + branch;

    if (unlikely(profile.bank_serial ||
                 profile.region[ESP32_TIMING_ROM].cached ||
                 profile.region[ESP32_TIMING_ROM].hit_extra_cycles ||
                 profile.region[ESP32_TIMING_SRAM].cached ||
                 profile.region[ESP32_TIMING_SRAM].hit_extra_cycles ||
                 (i->data.present && i->data.region != ESP32_TIMING_SRAM) ||
                 c->unit_ready[op->unit] > at ||
                 at > UINT64_MAX - 2ULL * UINT32_MAX ||
                 c->attempted == UINT64_MAX || c->retired == UINT64_MAX ||
                 c->accesses > UINT64_MAX - 2)) {
        checked(esp32_timing_finish(m, ESP32_TIMING_RETIRED));
        return;
    }
    c->accesses += 1 + i->data.present;
    c->attempted++;
    c->retired++;
    while (writes) {
        c->ready[ctz64(writes)] = ready;
        writes &= writes - 1;
    }
    c->next_issue = at + op->issue_cycles + branch;
    c->unit_ready[op->unit] = at + op->unit_cycles;
    c->completion = MAX(c->completion, MAX(c->next_issue, ready));
    m->pending = false;
}

void HELPER(esp32_issue)(CPUXtensaState *env, uint32_t pc, uint32_t encoded,
                         uint32_t reads, uint32_t writes)
{
    CycleCore *s = state(env);
    Esp32TimingModel *m = &s->model;
    unsigned shift = (env->sregs[WINDOW_BASE] * 4) & 63;
    unsigned len = encoded & 255;
    Esp32TimingInstruction insn = {
        .op = (encoded >> 8) & 255,
        .read_regs = rol64(reads, shift),
        .write_regs = rol64(writes, shift),
        .fetch = { true, ESP32_TIMING_ROM, pc, len, ESP32_TIMING_NO_BANK },
    };
    uint64_t regs = insn.read_regs | insn.write_regs;
    uint64_t at;
    uint64_t slot = 0;

    if (flash) {
        flash_fetch(env, pc, len);
    }

    if (s->solo_end) {
        if (m->pending) {
            retire_solo(s);
        }
        if (!(encoded & ESP32_CYCLE_LOCAL)) {
            synchronize_issue(env, pc);
        }
    } else if (s->limit > 1 || s->grant.issue) {
        /* An earlier instruction in this grant completed normally. The last
         * instruction is committed only after the TB actually returned. */
        if (m->pending) {
            checked(esp32_timing_finish(m, ESP32_TIMING_RETIRED));
            publish_access(s);
        }
        if (pc != s->expected_pc || (len != 2 && len != 3)) {
            defer_issue(env, pc, m->core[0].next_issue);
        }
        if (s->grant.issue) {
            MemoryGrant *g = &s->grant;
            uint64_t remaining = g->issue & ~g->started;
            bool data = insn.op == ESP32_TIMING_LOAD ||
                        insn.op == ESP32_TIMING_STORE;

            slot = remaining & -remaining;
            if (!slot || data != !!(g->access & slot) ||
                (insn.op == ESP32_TIMING_STORE) != !!(g->stores & slot) ||
                m->core[0].next_issue > ticks + ctz64(slot) ||
                (!data && insn.op != ESP32_TIMING_ALU &&
                 insn.op != ESP32_TIMING_BRANCH)) {
                defer_issue(env, pc, m->core[0].next_issue);
            }
            checked(esp32_timing_core_at(m, 0, ticks + ctz64(slot)));
            if (data && g->peer_access && !word_ready(s, slot)) {
                defer_issue(env, pc, m->core[0].next_issue);
            }
        } else if (insn.op != ESP32_TIMING_ALU &&
                   insn.op != ESP32_TIMING_BRANCH) {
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
    if (s->solo_end && at < s->solo_end) {
        /* The peer is asleep, and no timer is due within this bubble. */
        m->core[0].next_issue = at;
    } else if (s->solo_end || at != m->core[0].next_issue) {
        defer_issue(env, pc, at);
    }
    s->sequential_pc = pc + len;
    if (s->solo_end && (encoded & ESP32_CYCLE_LOCAL)) {
        /* The translator supplies a known class and length. The fixed
         * profile covers every class and fetch. Address checks follow
         * before the TCG memory operation. Keep the transaction open
         * until actual retirement, just as in the one-instruction path. */
        m->instruction = insn;
        m->pending = true;
    } else {
        checked(esp32_timing_begin(m, &insn));
    }
    if (slot) {
        s->grant.started |= slot;
    }
}

void HELPER(esp32_address)(CPUXtensaState *env, uint32_t addr, uint32_t size)
{
    CycleCore *s = state(env);
    Esp32TimingModel *m = &s->model;
    Esp32TimingInstruction *insn = &m->instruction;
    bool io = (addr >= 0x3ff00000 && addr < 0x3ff80000) ||
              (addr >= 0x60000000 && addr < 0x60100000);

    if (flash && insn->op == ESP32_TIMING_LOAD) {
        flash_access(env, addr, size, false);
    }

    if (s->solo_end) {
        bool store = insn->op == ESP32_TIMING_STORE;
        bool rom = !store && addr >= 0x3ff90000 && addr < 0x3ffa0000;

        /* Only DRAM and read-only DROM can continue without publishing
         * time. In particular an L32I may address an interrupt controller.
         * Never probe a device to learn its value. */
        if ((!in_dram(addr) && !rom) || (addr & (size - 1)) ||
            !direct_access(env, addr, store)) {
            /* I/O must be the last instruction of its TB. Exit before
             * the access so cpu_io_recompile cannot charge a retry. */
            s->retry_single = true;
            defer_issue(env, insn->fetch.physical_address,
                        m->core[0].next_issue);
        }
    }
    if (s->grant.issue) {
        if (addr != s->grant.addr || size != 4) {
            defer_issue(env, insn->fetch.physical_address, m->core[0].next_issue);
        }
        s->grant.accessed |= 1ULL << (m->core[0].next_issue - ticks);
    } else if (in_dram(addr)) {
        Bank *bank = bank_now(addr);
        uint64_t delta = m->core[0].next_issue - ticks;
        uint64_t bit = delta < 64 ? 1ULL << delta : 0;

        if (bank->busy & bit) {
            defer_issue(env, insn->fetch.physical_address, ticks + delta + 1);
        }
        bank->busy |= bit;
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

/* Called after a normal TB exit. Stay in the TCG loop only for the
 * sole runnable vCPU and only within the original event horizon. */
bool esp32_cycles_continue(CPUState *cpu)
{
    CycleCore *s = &cores[cpu->cpu_index];
    Esp32TimingModel *m = &s->model;
    Esp32TimingInstruction *insn = &m->instruction;

    if (!s->solo_end || s->fault || !m->pending) {
        return false;
    }
    if (insn->op == ESP32_TIMING_BRANCH || insn->op == ESP32_TIMING_CALL) {
        insn->taken = cpu_env(cpu)->pc != s->sequential_pc;
    }
    retire_solo(s);
    return m->core[0].next_issue < s->solo_end &&
           !qatomic_read(&cpu->exit_request) &&
           !qatomic_read(&cpu->interrupt_request) && cpu->cflags_next_tb == -1;
}

static void execute(CPUState *cpu)
{
    CycleCore *s = &cores[cpu->cpu_index];
    Esp32TimingModel *m = &s->model;
    Esp32TimingInstruction *insn = &m->instruction;
    uint32_t start_pc = cpu_env(cpu)->pc;
    int ret;

    current_cpu = cpu;
    s->fault = false;
    checked(esp32_timing_core_at(m, 0, ticks));
    bql_unlock();
    for (;;) {
        s->expected_pc = start_pc;
        ret = tcg_cpu_exec(cpu);
        /* Another TB is safe only after the real branch returned to the
         * verified header. Each iteration still executes all guest accesses. */
        if (!s->grant.block || s->grant.started == s->grant.issue ||
            ret != EXCP_INTERRUPT || s->fault || !m->pending ||
            insn->op != ESP32_TIMING_BRANCH || cpu_env(cpu)->pc != start_pc ||
            qatomic_read(&cpu->exit_request) ||
            qatomic_read(&cpu->interrupt_request)) {
            break;
        }
        insn->taken = true;
        checked(esp32_timing_finish(m, ESP32_TIMING_RETIRED));
    }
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
        if (flash) {
            flash->instruction[cpu->cpu_index].active = false;
        }
        if (outcome == ESP32_TIMING_RETIRED) {
            publish_access(s);
        }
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

/* Classified once during translation. Unlike a paired grant, a solo run
 * may change private shift/loop state. Only ordinary memory operations
 * with a generated address helper qualify. No atomic or special registers. */
bool esp32_cycles_local_op(const char *name)
{
    static const char *const extra[] = {
        "sll", "srl", "sra", "src", "ssr", "ssl", "ssai", "ssa8l",
        "l8ui", "l16si", "l16ui", "l32i", "l32i.n", "l32r",
        "s8i", "s16i", "s32i", "s32i.n",
        "j", "jx", "ret", "ret.n", "loop", "loopnez", "loopgtz",
    };

    for (unsigned i = 0; i < ARRAY_SIZE(extra); ++i) {
        if (!strcmp(name, extra[i])) {
            return true;
        }
    }
    return local_alu(name);
}

typedef enum CycleTest {
    TEST_UNKNOWN, TEST_EQZ, TEST_NEZ, TEST_LTZ, TEST_GEZ
} CycleTest;

typedef struct CycleOp {
    uint32_t encoding;
    uint32_t immediate;
    uint16_t reads, writes;
    uint8_t base;
    uint8_t len;
    uint8_t kind;
    uint8_t test;
    bool addi;
} CycleOp;

static bool decode_operands(CPUXtensaState *env, CycleOp *op,
                            xtensa_format fmt, xtensa_opcode opc,
                            xtensa_insnbuf slot)
{
    xtensa_isa isa = env->config->isa;
    const char *name = xtensa_opcode_name(isa, opc);
    int count = xtensa_opcode_num_operands(isa, opc);

    if (local_alu(name)) {
        op->kind = ESP32_TIMING_ALU;
        op->addi = !strcmp(name, "addi") || !strcmp(name, "addi.n") ||
                   !strcmp(name, "addmi");
    } else if (!strcmp(name, "l32i") || !strcmp(name, "l32i.n")) {
        op->kind = ESP32_TIMING_LOAD;
    } else if (!strcmp(name, "s32i") || !strcmp(name, "s32i.n")) {
        op->kind = ESP32_TIMING_STORE;
    } else if (!strcmp(name, "beqz") || !strcmp(name, "bnez") ||
               !strcmp(name, "bltz") || !strcmp(name, "bgez")) {
        op->kind = ESP32_TIMING_BRANCH;
        op->test = !strcmp(name, "beqz") ? TEST_EQZ :
                   !strcmp(name, "bnez") ? TEST_NEZ :
                   !strcmp(name, "bltz") ? TEST_LTZ : TEST_GEZ;
    } else {
        return false;
    }
    for (int i = 0; i < count; i++) {
        uint32_t value;
        bool reg = xtensa_operand_is_register(isa, opc, i);

        if (!reg && op->kind == ESP32_TIMING_ALU && !op->addi) {
            continue;
        }
        if (xtensa_operand_get_field(isa, opc, i, fmt, 0, slot, &value) ||
            xtensa_operand_decode(isa, opc, i, &value)) {
            return false;
        }
        if (reg) {
            char dir = xtensa_operand_inout(isa, opc, i);

            if (value >= 16 || xtensa_operand_regfile(isa, opc, i) !=
                env->config->a_regfile) {
                return false;
            }
            if (dir != 'o') {
                op->reads |= 1u << value;
            }
            if (dir != 'i') {
                op->writes |= 1u << value;
            }
            if (i == 1) {
                op->base = value;
            }
        } else if (op->kind == ESP32_TIMING_BRANCH) {
            if (xtensa_operand_undo_reloc(isa, opc, i, &value, 0) ||
                value == 3) {
                op->test = TEST_UNKNOWN;
            }
            op->immediate = value;
        } else if (op->addi) {
            op->immediate = value;
        } else {
            /* Both density and full-width offsets decode to bytes. */
            if (i != 2 || value > 1020 || (value & 3)) {
                return false;
            }
            op->immediate = value;
        }
    }
    return true;
}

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
        decode_operands(env, op, fmt, opc, slot)) {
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

static bool may_group(CPUState *cpu)
{
    CPUXtensaState *env = cpu_env(cpu);

    return !(curr_cflags(cpu) & CF_COUNT_MASK) &&
           QTAILQ_EMPTY(&cpu->breakpoints) &&
           QTAILQ_EMPTY(&cpu->watchpoints) && cpu->cflags_next_tb == -1 &&
           cpu_work_list_empty(cpu) && !qatomic_read(&cpu->interrupt_request) &&
           !qatomic_read(&cpu->exit_request) &&
           !env->sregs[ICOUNTLEVEL] && !env->sregs[IBREAKENABLE];
}

/* Never read an arbitrary guest address for preflight. Even a debug read
 * can invoke MMIO. Limit each scan to one executable private ROM page. */
static unsigned rom_bytes(CPUState *cpu)
{
    CycleCore *s = &cores[cpu->cpu_index];
    CPUXtensaState *env = cpu_env(cpu);
    uint32_t off = env->pc - s->base;

    if (!s->rom || off >= s->size || !may_group(cpu) ||
        !direct_access(env, env->pc, 2) ||
        (env->sregs[PS] & (PS_WOE | PS_EXCM)) == PS_WOE) {
        return 0;
    }
    return MIN(s->size - off, TARGET_PAGE_SIZE - (env->pc & ~TARGET_PAGE_MASK));
}

#define MAX_LOCAL 384

typedef struct LocalRun {
    uint32_t pc, lend;
    unsigned bytes, count, bound;
    uint8_t code[MAX_LOCAL * 3];
} LocalRun;

static unsigned private_prefix(CPUState *cpu, unsigned bytes, unsigned limit)
{
    static LocalRun runs[2][4];
    static unsigned replace[2];
    CycleCore *s = &cores[cpu->cpu_index];
    CPUXtensaState *env = cpu_env(cpu);
    uint32_t off = env->pc - s->base;
    const uint8_t *start = s->rom + off;
    LocalRun *cache = runs[cpu->cpu_index];
    unsigned n;

    for (unsigned i = 0; i < ARRAY_SIZE(runs[0]); i++) {
        LocalRun *run = &cache[i];

        if (run->pc == env->pc && run->lend == env->sregs[LEND] &&
            run->bound >= limit && run->bytes <= bytes &&
            !memcmp(start, run->code, run->bytes)) {
            return MIN(run->count, limit);
        }
    }
    for (n = 0; n < limit && bytes >= 2; n++) {
        CycleOp op = decode(env, s->rom + off, bytes);

        if (!op.len || (op.kind != ESP32_TIMING_ALU &&
                        op.kind != ESP32_TIMING_BRANCH) ||
            s->base + off + op.len == env->sregs[LEND]) {
            break;
        }
        off += op.len;
        bytes -= op.len;
        if (op.kind == ESP32_TIMING_BRANCH) {
            /* The branch itself is private. The next PC ends this TB. */
            n++;
            break;
        }
    }
    if (n > 1) {
        LocalRun *run = &cache[replace[cpu->cpu_index]++ % ARRAY_SIZE(runs[0])];

        run->pc = env->pc;
        run->lend = env->sregs[LEND];
        run->count = n;
        run->bound = limit;
        run->bytes = s->rom + off - start;
        memcpy(run->code, start, run->bytes);
    }
    return n;
}

/* Delay the earliest possible successor only for a proven taken branch.
 * This permits a slightly trailing peer to finish in the same dispatch.
 * TCG still executes the branch and determines the actual next PC. */
static unsigned branch_delay(CycleOp op, uint32_t value)
{
    bool taken;

    switch (op.test) {
    case TEST_EQZ: taken = value == 0; break;
    case TEST_NEZ: taken = value != 0; break;
    case TEST_LTZ: taken = (int32_t)value < 0; break;
    case TEST_GEZ: taken = (int32_t)value >= 0; break;
    default: return 0;
    }
    return taken ? profile.op[ESP32_TIMING_BRANCH].taken_extra_cycles : 0;
}

/* Repeat a proven short loop within the 64-cycle window. All memory bases
 * are invariant. The tested register is unchanged or updated exclusively
 * by constant adds to itself. Never speculate on a loaded value. */
static unsigned repeat_loop(MemoryGrant *g, CycleOp op, unsigned first,
                            unsigned end, unsigned limit, uint32_t value,
                            uint32_t delta)
{
    unsigned period = end - first;
    uint64_t issue = g->issue, access = g->access, stores = g->stores;
    unsigned count = ctpop64(issue);

    while (end + period <= limit) {
        value += delta;
        if (!branch_delay(op, value)) {
            break;
        }
        issue <<= period;
        access <<= period;
        stores <<= period;
        g->issue |= issue;
        g->access |= access;
        g->stores |= stores;
        g->block = count;
        g->period = period;
        end += period;
    }
    return end;
}

/*
 * A memory grant touches at most one aligned DRAM word per core. Its base
 * must be known before entry. Do not read memory to predict an address or
 * a branch. Scan one basic block and stop at the first unknown effect.
 * A load's destination is unavailable during the following issue slot.
 */
static unsigned memory_prefix(CPUState *cpu, unsigned bytes, unsigned limit,
                              MemoryGrant *g)
{
    CycleCore *s = &cores[cpu->cpu_index];
    CPUXtensaState *env = cpu_env(cpu);
    uint32_t off = env->pc - s->base;
    uint16_t modified = 0, load = 0, unknown = 0;
    uint16_t bases = 0, unstable = 0;
    uint32_t values[16];
    uint64_t first = MAX(s->model.core[0].next_issue, ticks);
    unsigned at;

    if (first - ticks >= limit) {
        return 0;
    }
    if (s->model.core[0].completion > first) {
        /* A preceding grant may have stopped just after a load. Carry
         * the one outstanding readiness slot into this scan. */
        unsigned shift = (env->sregs[WINDOW_BASE] * 4) & 63;

        if (s->model.core[0].completion != first + 1) {
            return 0;
        }
        for (unsigned i = 0; i < 16; i++) {
            if (s->model.core[0].ready[(i + shift) & 63] > first) {
                load |= 1u << i;
            }
        }
        /* An entry bubble is not part of a steady-state loop period. */
        unstable = UINT16_MAX;
    }
    at = first - ticks;
    memcpy(values, env->regs, sizeof(values));
    while (at < limit && bytes >= 2) {
        CycleOp op = decode(env, s->rom + off, bytes);

        if (!op.len || s->base + off + op.len == env->sregs[LEND]) {
            break;
        }
        if (load & (op.reads | op.writes)) {
            if (++at == limit) {
                break;
            }
        }
        if (op.kind == ESP32_TIMING_LOAD || op.kind == ESP32_TIMING_STORE) {
            uint32_t addr = env->regs[op.base] + op.immediate;

            if ((modified & (1u << op.base)) || !in_dram(addr) || (addr & 3) ||
                (g->access && addr != g->addr) ||
                !direct_access(env, addr, op.kind == ESP32_TIMING_STORE)) {
                break;
            }
            g->addr = addr;
            g->access |= 1ULL << at;
            if (op.kind == ESP32_TIMING_STORE) {
                g->stores |= 1ULL << at;
            }
            bases |= 1u << op.base;
        }
        g->issue |= 1ULL << at++;
        if (op.kind == ESP32_TIMING_BRANCH) {
            if (op.reads && !(op.reads & unknown)) {
                int reg = ctz32(op.reads);
                unsigned delay = branch_delay(op, values[reg]);

                at = MIN(limit, at + delay);
                if (delay && g->access && !(modified & bases) &&
                    !(op.reads & unstable) &&
                    s->base + off + op.immediate == env->pc) {
                    return repeat_loop(g, op, first - ticks, at, limit,
                                       values[reg], values[reg] - env->regs[reg]);
                }
            }
            break;
        }
        if (!op.addi || op.writes != op.reads) {
            unstable |= op.writes;
        }
        if (op.addi && op.writes && op.reads && !(op.reads & unknown)) {
            values[ctz32(op.writes)] = values[ctz32(op.reads)] + op.immediate;
            unknown &= ~op.writes;
        } else {
            unknown |= op.writes;
        }
        load = op.kind == ESP32_TIMING_LOAD ? op.writes : 0;
        modified |= op.writes;
        bytes -= op.len;
        off += op.len;
    }
    return at;
}

typedef enum MemoryOrder {
    NO_GRANT, DISJOINT, PRO_FIRST, APP_FIRST, INTERLEAVED
} MemoryOrder;

static MemoryOrder plan_memory(CPUState *owner, CPUState *peer, unsigned a,
                               unsigned b, unsigned limit)
{
    MemoryGrant plan[2] = { 0 };
    MemoryOrder order = DISJOINT;
    uint64_t mask, verified;

    /* Neither stream may pass the other's first unverified instruction. */
    limit = memory_prefix(owner, a, MIN(limit, 64), &plan[0]);
    if (!plan[0].access) {
        return NO_GRANT;
    }
    limit = memory_prefix(peer, b, limit, &plan[1]);
    if (limit < 2 || !plan[1].access) {
        return NO_GRANT;
    }
    verified = mask = UINT64_MAX >> (64 - limit);
    /* Round each stream against the original window. Rounding the second
     * against an already shortened first can keep cutting alternate loops
     * when one stream consumes the other's just-written value. */
    for (unsigned i = 0; i < 2; ++i) {
        MemoryGrant *g = &plan[i];
        unsigned count = ctpop64(g->issue & verified);

        if (g->block && count > g->block && count % g->block) {
            unsigned end = ctz64(g->issue) + (count / g->block) * g->period;

            mask &= UINT64_MAX >> (64 - end);
        }
    }
    if (plan[0].addr == plan[1].addr) {
        /* A single worker handles one change of owner per group. With
         * two workers, hand off the word inside the checked window if
         * several changes of owner are needed and no bank slot ties. */
        unsigned first = ctz64(plan[0].access) > ctz64(plan[1].access);
        uint64_t other = plan[first ^ 1].access;
        uint64_t start = other & -other;
        uint64_t resume = plan[first].access & ~(start - 1);

        if ((resume & mask) && qemu_tcg_mttcg_enabled() &&
            !(plan[0].access & plan[1].access & mask)) {
            order = INTERLEAVED;
        } else {
            if (resume) {
                mask &= (resume & -resume) - 1;
            }
            order = first ? APP_FIRST : PRO_FIRST;
        }
    }
    for (unsigned i = 0; i < 2; ++i) {
        /* Cutting at the leading loop header can strand the other core
         * between its last store and its branch. Finish a verified private
         * tail within the original deadline if no memory access was cut
         * from that core. Both loops can then restart at their own phase. */
        bool tail = plan[0].addr == plan[1].addr && qemu_tcg_mttcg_enabled() &&
                    !(plan[i].access & verified & ~mask);

        plan[i].issue &= tail ? verified : mask;
        plan[i].access &= mask;
        plan[i].stores &= mask;
        if (!plan[i].access ||
            (order == DISJOINT && ctpop64(plan[i].issue) < 2) ||
            (bank_now(plan[i].addr)->busy & plan[i].access)) {
            return NO_GRANT;
        }
    }
    /* Distinct words can share a bank only at different issue times. Let
     * the normal arbiter establish priority if two requests arrive together. */
    if (bank_index(plan[0].addr) == bank_index(plan[1].addr) &&
        (plan[0].access & plan[1].access)) {
        return NO_GRANT;
    }
    if (order == INTERLEAVED) {
        for (unsigned i = 0; i < 2; ++i) {
            plan[i].peer_access = plan[i ^ 1].access;
            plan[i].peer_stores = plan[i ^ 1].stores;
            qatomic_set(&progress[i].through, 0);
        }
    }
    cores[0].grant = plan[0];
    cores[1].grant = plan[1];
    return order;
}

static void join_memory(unsigned *turn, MemoryOrder order)
{
    uint64_t different = cores[0].grant.started ^ cores[1].grant.started;

    /* Two issues at one timestamp preserve rotating priority. A lone
     * issue gives the next tie to the other core. Account actual prefixes. */
    if (different) {
        uint64_t last = 1ULL << (63 - clz64(different));

        *turn = !!(cores[0].grant.started & last);
    }
    if (cores[0].grant.accessed && cores[1].grant.accessed) {
        if (order == DISJOINT) {
            memory_pairs++;
        } else {
            ordered_groups++;
            interleaved_groups += order == INTERLEAVED;
        }
    }
    for (unsigned i = 0; i < 2; ++i) {
        MemoryGrant *g = &cores[i].grant;

        bank_now(g->addr)->busy |= g->accessed;
        *g = (MemoryGrant) { 0 };
    }
}

/* With PRO asleep, APP may keep the scheduling token across short TBs.
 * The coordinator is waiting for this very dispatch. Check the BQL,
 * both CPUs and the current timer list between runs. Never process
 * callbacks here or cross a timer boundary, stop, wakeup or rate change. */
static void finish_solo_dispatch(CPUState *cpu)
{
    CycleCore *s = &cores[cpu->cpu_index];
    uint32_t hz = clock_get_hz(XTENSA_CPU(cpu)->clock);

    for (unsigned n = 0; n < 64 && !esp32_cycles_realtime; n++) {
        uint64_t next = s->model.core[0].next_issue;
        uint64_t until = UINT64_MAX;
        int64_t ns;

        if (!cpu_can_run(first_cpu) || !cpu_thread_is_idle(first_cpu) ||
            !cpu_can_run(cpu) || cpu_thread_is_idle(cpu) || !may_group(cpu) ||
            s->fault || clock_get_hz(XTENSA_CPU(cpu)->clock) != hz ||
            next < ticks || (next == ticks && !s->retry_single)) {
            return;
        }
        ns = qemu_clock_deadline_ns_all(QEMU_CLOCK_VIRTUAL,
                                        QEMU_TIMER_ATTR_ALL);
        if (ns == 0) {
            return;
        }
        if (ns > 0) {
            until = until_event(ns, hz);
        }
        if (next - ticks >= until) {
            return;
        }
        until -= next - ticks;
        advance(next - ticks, hz);
        if (s->retry_single || until == 1) {
            s->retry_single = false;
            s->solo_end = 0;
            s->limit = 1;
        } else {
            s->solo_end = ticks + MIN(until, MAX_LOCAL);
            s->limit = 128;
        }
        execute(cpu);
    }
}

static G_NORETURN void app_worker(CPUState *cpu)
{
    for (;;) {
        qemu_wait_io_event_common(cpu);
        if (dispatched) {
            if (cpu_can_run(cpu) && !cpu_thread_is_idle(cpu)) {
                execute(cpu);
                if (cores[cpu->cpu_index].solo_end) {
                    finish_solo_dispatch(cpu);
                }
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
        cores[i].limit = limit ? limit : ctpop64(cores[i].grant.issue);
        before[i] = cores[i].model.core[0].retired;
    }
    if (threaded) {
        handoffs++;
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
    if (pro && app && !cores[0].grant.peer_access) {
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
        unsigned runnable = 0;
        unsigned limit = flash ? 1 : MAX_LOCAL;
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
            uint64_t at;

            if (flash) {
                flash_ready_edge(cpu);
            }
            at = MAX(ticks, s->model.core[0].next_issue);

            if (!cpu_can_run(cpu) || cpu_thread_is_idle(cpu)) {
                continue;
            }
            runnable |= 1u << cpu->cpu_index;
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
        if (runnable == 3 && limit > 1) {
            unsigned a = rom_bytes(owner), b = rom_bytes(peer);
            unsigned count = 0;

            if (a && b && ready == 3 &&
                cores[0].model.core[0].completion <= ticks &&
                cores[1].model.core[0].completion <= ticks) {
                count = private_prefix(owner, a, limit);
                count = private_prefix(peer, b, count);
            }
            if (count > 1) {
                dispatch(owner, peer, true, true, count);
                idle_events = 0;
                continue;
            }
            MemoryOrder order = a && b ? plan_memory(owner, peer, a, b, limit)
                                       : NO_GRANT;
            if (order != NO_GRANT) {
                if (order == DISJOINT || order == INTERLEAVED) {
                    dispatch(owner, peer, true, true, 0);
                } else {
                    bool app = order == APP_FIRST;
                    MemoryGrant *first = &cores[app].grant;

                    dispatch(owner, peer, !app, app, 0);
                    /* An early exit cannot give the second worker ownership. */
                    if (first->started == first->issue &&
                        first->accessed == first->access &&
                        cpu_can_run(owner) && cpu_can_run(peer)) {
                        dispatch(owner, peer, app, !app, 0);
                    }
                }
                join_memory(&turn, order);
                idle_events = 0;
                continue;
            }
        }
        Esp32TimingCore *core = &cores[selected->cpu_index].model.core[0];
        uint64_t attempted = core->attempted;

        CycleCore *s = &cores[selected->cpu_index];
        if (runnable != 3 && limit > 1 && !s->retry_single &&
            may_group(selected)) {
            uint64_t before = core->retired;

            /* Fixed TB size keeps the translation cache independent of
             * the remaining timer budget. Every issue checks the budget. */
            s->solo_end = ticks + limit;
            dispatch(owner, peer, selected == owner, selected == peer, 128);
            s->solo_end = 0;
            solo_insns += core->retired - before;
            solo_grants++;
        } else {
            s->retry_single = false;
            dispatch(owner, peer, selected == owner, selected == peer, 1);
        }
        idle_events = 0;
        /* A kick before entry must not change the arbiter's tie break. */
        if (core->attempted != attempted) {
            turn = selected->cpu_index ^ 1;
        }
    }
}
