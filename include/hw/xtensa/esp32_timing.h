/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_XTENSA_ESP32_TIMING_H
#define HW_XTENSA_ESP32_TIMING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Accounting prototype only: no CPU, translator, timer or QOM integration. */
#define ESP32_TIMING_SCHEMA 1
#define ESP32_TIMING_CORES 2
#define ESP32_TIMING_REGS 64
#define ESP32_TIMING_BANKS 16
#define ESP32_TIMING_MAX_WAYS 4
#define ESP32_TIMING_NO_BANK UINT32_MAX
#define ESP32_TIMING_NO_EVENT UINT64_MAX

typedef enum Esp32TimingMode {
    ESP32_TIMING_FAST,
    ESP32_TIMING_ACCOUNT_ONLY,
} Esp32TimingMode;

typedef enum Esp32TimingResult {
    ESP32_TIMING_OK,
    ESP32_TIMING_DISABLED,
    ESP32_TIMING_INVALID,
    ESP32_TIMING_PENDING,
    ESP32_TIMING_UNKNOWN,
    ESP32_TIMING_OVERFLOW,
} Esp32TimingResult;

typedef enum Esp32TimingClass {
    ESP32_TIMING_ALU, ESP32_TIMING_LOAD, ESP32_TIMING_STORE,
    ESP32_TIMING_BRANCH, ESP32_TIMING_CALL, ESP32_TIMING_MUL,
    ESP32_TIMING_DIV, ESP32_TIMING_BARRIER, ESP32_TIMING_FPU,
    ESP32_TIMING_SYSTEM, ESP32_TIMING_CLASSES,
} Esp32TimingClass;

typedef enum Esp32TimingRegion {
    ESP32_TIMING_ROM, ESP32_TIMING_SRAM, ESP32_TIMING_RTC,
    ESP32_TIMING_FLASH, ESP32_TIMING_PSRAM, ESP32_TIMING_MMIO,
    ESP32_TIMING_REGIONS,
} Esp32TimingRegion;

typedef enum Esp32TimingOutcome {
    ESP32_TIMING_RETIRED,
    ESP32_TIMING_FAULT_BEFORE_DATA,
    ESP32_TIMING_FAULT_AFTER_DATA,
} Esp32TimingOutcome;

typedef struct Esp32TimingOpCost {
    bool covered;
    unsigned unit; /* Explicit resource mapping, e.g. shared load/store unit. */
    uint32_t issue_cycles;
    uint32_t result_cycles;
    uint32_t unit_cycles;
    uint32_t taken_extra_cycles;
} Esp32TimingOpCost;

typedef struct Esp32TimingRegionCost {
    bool covered;
    bool cached;
    bool block_issue;
    uint32_t hit_extra_cycles;
    uint32_t miss_extra_cycles;
    uint32_t bank_service_cycles;
} Esp32TimingRegionCost;

typedef struct Esp32TimingProfile {
    unsigned schema;
    const char *id;
    const char *source_kind; /* "synthetic" or "estimate", never certified. */
    bool calibration_required;
    bool bank_serial;
    bool fault_cost_covered;
    uint32_t fault_cycles;
    uint32_t cache_sets;
    uint32_t cache_ways;
    uint32_t cache_line_bytes;
    Esp32TimingOpCost op[ESP32_TIMING_CLASSES];
    Esp32TimingRegionCost region[ESP32_TIMING_REGIONS];
} Esp32TimingProfile;

typedef struct Esp32TimingAccess {
    bool present;
    unsigned region;
    uint64_t physical_address; /* Caller resolves MMU/aliases, not this model. */
    uint32_t bytes;            /* At most eight; a split can touch two lines. */
    uint32_t bank;
} Esp32TimingAccess;

typedef struct Esp32TimingInstruction {
    unsigned core;
    unsigned op;
    uint64_t read_regs;  /* Physical AR indices after window resolution. */
    uint64_t write_regs;
    bool taken;
    Esp32TimingAccess fetch;
    Esp32TimingAccess data;
} Esp32TimingInstruction;

typedef struct Esp32TimingLine {
    uint64_t tag;
    uint8_t rank; /* Explicit approximate LRU policy: zero is most recent. */
    bool valid;
} Esp32TimingLine;

typedef struct Esp32TimingCore {
    uint64_t next_issue;
    uint64_t completion;
    uint64_t ready[ESP32_TIMING_REGS];
    uint64_t unit_ready[ESP32_TIMING_CLASSES];
    uint64_t attempted, retired, faulted, dependency_wait;
    uint64_t accesses, cache_hits, cache_misses, bank_wait;
} Esp32TimingCore;

typedef struct Esp32TimingModel {
    Esp32TimingMode mode;
    Esp32TimingResult error;
    const Esp32TimingProfile *profile;
    Esp32TimingLine *lines; /* Caller-owned host model state, not guest RAM. */
    size_t line_count;
    Esp32TimingCore core[ESP32_TIMING_CORES];
    uint64_t bank_ready[ESP32_TIMING_BANKS];
    uint64_t unknown_events;
    bool pending; /* Single accounting transaction; no concurrent callers. */
    Esp32TimingInstruction instruction;
} Esp32TimingModel;

typedef struct Esp32TimingClock {
    uint64_t ns;
    uint8_t twelfths; /* Exact CPU clock fractions for 40/80/160/240 MHz. */
} Esp32TimingClock;

Esp32TimingResult esp32_timing_init(Esp32TimingModel *m, Esp32TimingMode mode,
    const Esp32TimingProfile *profile, Esp32TimingLine *lines, size_t count);
Esp32TimingResult esp32_timing_begin(Esp32TimingModel *m,
    const Esp32TimingInstruction *instruction);
Esp32TimingResult esp32_timing_finish(Esp32TimingModel *m,
    Esp32TimingOutcome outcome);
Esp32TimingResult esp32_timing_flush(Esp32TimingModel *m, unsigned core);
Esp32TimingResult esp32_timing_core_at(Esp32TimingModel *m, unsigned core,
    uint64_t logical_cycle);
Esp32TimingResult esp32_timing_clock_add(Esp32TimingClock *clock,
    uint64_t cycles, uint32_t hz);
uint64_t esp32_timing_completion(const Esp32TimingModel *m);
Esp32TimingResult esp32_timing_next(const Esp32TimingModel *m,
    unsigned runnable_mask, uint64_t now, uint64_t device_event,
    uint64_t *next);

#endif
