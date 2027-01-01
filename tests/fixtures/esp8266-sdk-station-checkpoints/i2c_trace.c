/* SPDX-License-Identifier: CC0-1.0
 * Optional link-time observation of the pinned official SDK's own operations.
 * Use --wrap=rom_i2c_readReg and --wrap=rom_i2c_writeReg; never replace the ROM
 * pointer with the SDK pointer. The pinned SDK table has external relocations
 * for these two functions. Final ELF/table/IRAM joins are required before use.
 *
 * This adds no I2C command or readback. Original functions retain all actual
 * locking, busy polling, register writes and returned bytes. Observation still
 * perturbs instruction timing. CCOUNT is a wrapping CPU counter, not a time or
 * RF calibration result. UART output occurs only after the caller stops and
 * deinitializes Wi-Fi. Raw records belong in private local captures.
 */
#include <stdint.h>
#include <stdio.h>
#include "esp_attr.h"
#include "i2c_trace.h"
#include "rfpll_status_trace.h"
#include "rfpll_order_trace.h"

#define TRACE_HOST1_BLOCK 0x62U
#define TRACE_RFPLL_BLOCK 0x63U
#define TRACE_TARGETS 11U
#define TRACE_KINDS 2U
#define TRACE_PER_TARGET_KIND 8U
#define TRACE_RECORDS (TRACE_TARGETS * TRACE_KINDS * TRACE_PER_TARGET_KIND)
#define TRACE_NO_RECORD UINT32_MAX
#define TRACE_READ 0U
#define TRACE_WRITE 1U

struct trace_record {
    uint32_t kind;
    uint32_t block_host_reg;
    uint32_t requested;
    uint32_t returned;
    uint32_t cycles_before;
    uint32_t cycles_after;
    uint32_t phase;
    uint32_t complete;
};

static volatile struct trace_record records[TRACE_RECORDS];
static volatile uint32_t used;
static volatile uint32_t dropped[TRACE_TARGETS][TRACE_KINDS];
static volatile uint8_t accepted[TRACE_TARGETS][TRACE_KINDS];
static volatile uint32_t phase;
static volatile uint32_t enabled = 1;
/* Count every completed selected read, independently of the old prefix quota.
 * Change records are bounded; per-phase first/last/counters continue after
 * that bound. Journal order after SDK returns is not full hardware ordering:
 * interrupt preemption may delay recording a completed call. */
static volatile struct rfpll_status_trace status_trace;
/* Independent journal includes host0/block0x63/reg1, absent from the old
 * per-key prefix. Raw write bytes and read results stay in local captures. */
static volatile struct rfpll_order_trace order_trace;

/* Scalar call0 ABI: pinned SDK bodies narrow all input fields to one byte,
 * read returns one byte, write has no consumed return value. Do not redirect
 * either __real symbol to mask ROM: this SDK implements additional locking. */
extern uint8_t __real_rom_i2c_readReg(uint8_t block, uint8_t host, uint8_t reg);
extern void __real_rom_i2c_writeReg(uint8_t block, uint8_t host, uint8_t reg,
                                 uint8_t value);

static inline __attribute__((always_inline)) uint32_t interrupt_save(void)
{
    uint32_t previous;
    __asm__ volatile ("rsil %0, 15" : "=a" (previous) : : "memory");
    return previous;
}

static inline __attribute__((always_inline)) void interrupt_restore(uint32_t ps)
{
    __asm__ volatile ("wsr.ps %0\n\trsync" : : "a" (ps) : "memory");
}

static inline __attribute__((always_inline)) uint32_t cycles(void)
{
    uint32_t result;
    __asm__ volatile ("rsr.ccount %0" : "=a" (result));
    return result;
}

static inline __attribute__((always_inline)) int target(uint8_t block,
                                                       uint8_t host,
                                                       uint8_t reg)
{
    /* Literal branches avoid flash-resident switch/jump tables in callbacks. */
    if (block == TRACE_RFPLL_BLOCK && host == 0) {
        if (reg == 0) { return 0; }
        if (reg == 3) { return 1; }
        if (reg == 4) { return 2; }
        if (reg == 5) { return 3; }
    }
    if (block == TRACE_HOST1_BLOCK && host == 1) {
        if (reg == 0) { return 4; }
        if (reg == 1) { return 5; }
        if (reg == 4) { return 6; }
        if (reg == 5) { return 7; }
        if (reg == 7) { return 8; }
        if (reg == 10) { return 9; }
        if (reg == 11) { return 10; }
    }
    return -1;
}

static uint32_t IRAM_ATTR begin(uint32_t kind, uint8_t block, uint8_t host,
                                uint8_t reg, uint8_t value)
{
    int key = target(block, host, reg);
    uint32_t slot = TRACE_NO_RECORD;
    uint32_t ps;
    if (key < 0) {
        return slot;
    }
    ps = interrupt_save();
    if (enabled) {
        if (accepted[key][kind] < TRACE_PER_TARGET_KIND && used < TRACE_RECORDS) {
            slot = used++;
            accepted[key][kind]++;
            records[slot].kind = kind;
            records[slot].block_host_reg = ((uint32_t)block << 16) |
                                          ((uint32_t)host << 8) | reg;
            records[slot].requested = value;
            records[slot].returned = 0;
            records[slot].phase = phase;
            records[slot].complete = 0;
            records[slot].cycles_before = cycles();
        } else if (dropped[key][kind] != UINT32_MAX) {
            dropped[key][kind]++;
        }
    }
    interrupt_restore(ps);
    return slot;
}

static void IRAM_ATTR end(uint32_t slot, uint32_t returned)
{
    if (slot != TRACE_NO_RECORD) {
        uint32_t after = cycles();
        uint32_t ps = interrupt_save();
        records[slot].cycles_after = after;
        records[slot].returned = returned;
        __asm__ volatile ("memw" : : : "memory");
        records[slot].complete = 1;
        interrupt_restore(ps);
    }
}

uint8_t IRAM_ATTR __wrap_rom_i2c_readReg(uint8_t block, uint8_t host, uint8_t reg)
{
    uint32_t slot = begin(TRACE_READ, block, host, reg, 0);
    uint8_t result = __real_rom_i2c_readReg(block, host, reg);
    end(slot, result);
    if (block == TRACE_HOST1_BLOCK && host == 1 && reg == 7) {
        uint32_t after = cycles();
        uint32_t ps = interrupt_save();
        if (enabled) {
            rfpll_status_observe(&status_trace, phase, result, after);
            rfpll_order_observe(&order_trace, RFPLL_ORDER_READ,
                                block, host, reg, result, phase, after);
        }
        interrupt_restore(ps);
    }
    return result;
}

void IRAM_ATTR __wrap_rom_i2c_writeReg(uint8_t block, uint8_t host, uint8_t reg,
                                     uint8_t value)
{
    uint32_t slot = begin(TRACE_WRITE, block, host, reg, value);
    __real_rom_i2c_writeReg(block, host, reg, value);
    end(slot, 0); /* No invented readback or return value for a write. */
    {
        uint32_t after = cycles();
        uint32_t ps = interrupt_save();
        if (enabled) {
            rfpll_order_observe(&order_trace, RFPLL_ORDER_WRITE,
                                block, host, reg, value, phase, after);
        }
        interrupt_restore(ps);
    }
}

void esp8266_i2c_trace_phase(uint32_t next_phase)
{
    uint32_t ps = interrupt_save();
    phase = next_phase;
    interrupt_restore(ps);
}

void esp8266_i2c_trace_dump(void)
{
    uint32_t ps = interrupt_save();
    uint32_t count = used;
    enabled = 0;
    interrupt_restore(ps);
    if (count > TRACE_RECORDS) {
        printf("ESP8266_I2C_ERROR invalid_record_count\n");
        return;
    }
    printf("ESP8266_I2C_META schema=1 records=%lu limit=%u per_key_kind=%u\n",
           (unsigned long)count, TRACE_RECORDS, TRACE_PER_TARGET_KIND);
    for (uint32_t i = 0; i < count; i++) {
        const volatile struct trace_record *r = &records[i];
        printf("ESP8266_I2C seq=%lu kind=%lu key=%06lx in=%02lx out=%02lx c0=%08lx c1=%08lx phase=%lu complete=%lu\n",
               (unsigned long)i, (unsigned long)r->kind,
               (unsigned long)r->block_host_reg, (unsigned long)r->requested,
               (unsigned long)r->returned, (unsigned long)r->cycles_before,
               (unsigned long)r->cycles_after, (unsigned long)r->phase,
               (unsigned long)r->complete);
    }
    for (uint32_t key = 0; key < TRACE_TARGETS; key++) {
        for (uint32_t kind = 0; kind < TRACE_KINDS; kind++) {
            printf("ESP8266_I2C_COUNTS key=%lu kind=%lu stored=%u dropped=%lu\n",
                   (unsigned long)key, (unsigned long)kind,
                   (unsigned)accepted[key][kind],
                   (unsigned long)dropped[key][kind]);
        }
    }
    printf("ESP8266_I2C_COMPLETE\n");
    printf("ESP8266_RFPLL_STATUS_META schema=1 reads=%lu phases=%u change_limit=%u changes=%lu dropped=%lu invalid_phase=%lu saturated=%lu\n",
           (unsigned long)status_trace.reads, RFPLL_STATUS_PHASES,
           RFPLL_STATUS_CHANGES, (unsigned long)status_trace.changes,
           (unsigned long)status_trace.dropped_changes,
           (unsigned long)status_trace.invalid_phase,
           (unsigned long)status_trace.saturated);
    for (uint32_t i = 0; i < RFPLL_STATUS_PHASES; i++) {
        const volatile struct rfpll_status_phase *p = &status_trace.phases[i];
        printf("ESP8266_RFPLL_STATUS_PHASE index=%lu reads=%lu false=%lu true=%lu first=%02lx last=%02lx c0=%08lx c1=%08lx value_changes=%lu\n",
               (unsigned long)i, (unsigned long)p->reads,
               (unsigned long)p->predicate_false,
               (unsigned long)p->predicate_true,
               (unsigned long)p->first, (unsigned long)p->last,
               (unsigned long)p->first_cycle, (unsigned long)p->last_cycle,
               (unsigned long)p->value_changes);
    }
    for (uint32_t i = 0; i < status_trace.changes && i < RFPLL_STATUS_CHANGES; i++) {
        const volatile struct rfpll_status_change *e = &status_trace.events[i];
        printf("ESP8266_RFPLL_STATUS_CHANGE seq=%lu read=%lu phase=%lu value=%02lx cycle=%08lx\n",
               (unsigned long)i, (unsigned long)e->read,
               (unsigned long)e->phase, (unsigned long)e->value,
               (unsigned long)e->cycle);
    }
    printf("ESP8266_RFPLL_STATUS_COMPLETE\n");
    printf("ESP8266_RFPLL_ORDER_META schema=1 operations=%lu reads=%lu writes=%lu repeated=%lu limit=%u stored=%lu dropped=%lu invalid_phase=%lu saturated=%lu\n",
           (unsigned long)order_trace.operations,
           (unsigned long)order_trace.reads, (unsigned long)order_trace.writes,
           (unsigned long)order_trace.repeated_reads, RFPLL_ORDER_EVENTS,
           (unsigned long)order_trace.stored, (unsigned long)order_trace.dropped,
           (unsigned long)order_trace.invalid_phase,
           (unsigned long)order_trace.saturated);
    for (uint32_t i = 0; i < order_trace.stored && i < RFPLL_ORDER_EVENTS; i++) {
        const volatile struct rfpll_order_event *e = &order_trace.events[i];
        printf("ESP8266_RFPLL_ORDER_EVENT seq=%lu operation=%lu kind=%lu key=%06lx value=%02lx phase=%lu cycle=%08lx\n",
               (unsigned long)i, (unsigned long)e->operation,
               (unsigned long)e->kind, (unsigned long)e->key,
               (unsigned long)e->value, (unsigned long)e->phase,
               (unsigned long)e->cycle);
    }
    printf("ESP8266_RFPLL_ORDER_COMPLETE\n");
    fflush(stdout);
}
