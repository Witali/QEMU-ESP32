/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef HW_XTENSA_ESP32_CYCLES_H
#define HW_XTENSA_ESP32_CYCLES_H

#include "hw/xtensa/esp32_timing.h"
#include "hw/xtensa/esp32_flash_cache.h"

/* Fixed at machine creation. Only classic ESP32 exposes this option. */
extern bool esp32_cycles_enabled;
extern bool esp32_cycles_realtime;
typedef bool (*Esp32FlashResolver)(void *opaque, unsigned core,
    uint32_t address, uint32_t *physical, unsigned *available,
    MemoryRegion **region);
void esp32_cycles_init_flash(Object *machine, Esp32FlashCache *model,
    uint64_t *generation, void *opaque, Esp32FlashResolver resolve);
void esp32_cycles_free_flash(Object *owner);
/* Upper bit of the translator's length/class argument. */
#define ESP32_CYCLE_LOCAL (1u << 16)
bool esp32_cycles_local_op(const char *name);
void esp32_cycles_set_rom(unsigned index, const uint8_t *rom,
                          uint32_t base, uint32_t size);
unsigned esp32_cycles_limit(CPUState *cpu);
bool esp32_cycles_continue(CPUState *cpu);
void esp32_cycles_init(Object *machine);
void esp32_cycles_reset(CPUState *cpu);
void esp32_cycles_run(CPUState *cpu) G_NORETURN;
int64_t esp32_cycles_ns(void);
uint64_t esp32_cycles_ticks(void);
int64_t esp32_cycles_compare(uint64_t delta, uint64_t hz);
void esp32_cycles_exception(CPUState *cpu);

#endif
