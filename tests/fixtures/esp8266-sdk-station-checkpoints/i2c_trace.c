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
    return result;
}

void IRAM_ATTR __wrap_rom_i2c_writeReg(uint8_t block, uint8_t host, uint8_t reg,
                                     uint8_t value)
{
    uint32_t slot = begin(TRACE_WRITE, block, host, reg, value);
    __real_rom_i2c_writeReg(block, host, reg, value);
    end(slot, 0); /* No invented readback or return value for a write. */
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
    fflush(stdout);
}
