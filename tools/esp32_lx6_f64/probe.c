/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Classic ESP32, ROM download mode, call0 ABI. No flash or SD accesses. */
#include <stdint.h>
#include "vectors.h"

typedef uint32_t u32;
typedef struct {
    volatile u32 ready;
    volatile u32 requested;
    volatile u32 completed;
    volatile u32 app[5];
} Link;

#define LINK ((Link *)0x3ffb0000)
#define REG(addr) (*(volatile u32 *)(addr))
#define UART0 0x3ff40000
#define DPORT 0x3ff00000

extern void app_entry(void);
extern void measure(const u32 *v, u32 *out, u32 index);

static inline void fence(void)
{
    __asm__ volatile("memw" ::: "memory");
}

static inline u32 prid(void)
{
    u32 id;
    __asm__ volatile("rsr.prid %0" : "=a"(id));
    return id;
}

static void send(u32 v)
{
    for (int i = 0; i < 4; ++i, v >>= 8) {
        while (((REG(UART0 + 0x1c) >> 16) & 255) >= 110) {
        }
        REG(UART0) = v & 255;
    }
}

static u32 update(u32 crc, u32 v)
{
    crc ^= v;
    for (int i = 0; i < 32; ++i) {
        crc = (crc >> 1) ^ ((0u - (crc & 1)) & 0xedb88320u);
    }
    return crc;
}

static u32 emit(u32 crc, u32 v)
{
    send(v);
    return update(crc, v);
}

void app_main(void)
{
    u32 seq = 0;
    LINK->ready = prid();
    for (u32 i = 0; i < NINPUTS; ++i) {
        for (u32 j = 0; j < NOPS; ++j) {
            u32 out[5];
            ++seq;
            while (LINK->requested != seq) {
            }
            fence();
            measure(inputs[i], out, j);
            for (int k = 0; k < 5; ++k) {
                LINK->app[k] = out[k];
            }
            fence();
            LINK->completed = seq;
        }
    }
    for (;;) {
    }
}

void pro_main(void)
{
    u32 crc = ~0u;
    u32 input_crc = ~0u;
    u32 errors = 0;
    u32 seq = 0;
    /* Keep the first marker separate from the ROM's MEM_END response. */
    for (int i = 0; i < 80; ++i) {
        send(0);
    }
    for (u32 i = 0; i < NINPUTS; ++i) {
        for (int k = 0; k < 7; ++k) {
            input_crc = update(input_crc, inputs[i][k]);
        }
    }
    LINK->ready = LINK->requested = LINK->completed = 0;
    fence();
    REG(DPORT + 0x30) = 1;
    REG(DPORT + 0x34) = 0;
    REG(DPORT + 0x2c) = 1;
    REG(DPORT + 0x2c) = 0;
    REG(DPORT + 0x38) = (u32)app_entry;
    fence();
    while (!LINK->ready) {
    }
    send(0x36584c46);
    send(0x31465044);
    crc = emit(crc, prid());
    crc = emit(crc, LINK->ready);
    crc = emit(crc, NINPUTS);
    crc = emit(crc, NOPS);
    crc = emit(crc, ~input_crc);
    for (u32 i = 0; i < NINPUTS; ++i) {
        for (u32 j = 0; j < NOPS; ++j) {
            u32 out[5];
            LINK->requested = ++seq;
            fence();
            measure(inputs[i], out, j);
            while (LINK->completed != seq) {
            }
            fence();
            for (int k = 0; k < 5; ++k) {
                errors += out[k] != LINK->app[k];
                crc = emit(crc, out[k]);
            }
        }
    }
    crc = emit(crc, errors);
    send(~crc);
    for (;;) {
    }
}
