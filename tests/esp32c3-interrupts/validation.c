/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <stdint.h>
#include "interrupt_core0_reg.h"
#include "system_reg.h"

/* Expectations: ESP32-C3 TRM 1.4 section 1.5 and chapter 8; addresses from official IDF. */
static const uintptr_t sources[] = {
    SYSTEM_CPU_INTR_FROM_CPU_0_REG, SYSTEM_CPU_INTR_FROM_CPU_1_REG,
    SYSTEM_CPU_INTR_FROM_CPU_2_REG, SYSTEM_CPU_INTR_FROM_CPU_3_REG
};
static const uintptr_t maps[] = {
    INTERRUPT_CORE0_CPU_INTR_FROM_CPU_0_MAP_REG,
    INTERRUPT_CORE0_CPU_INTR_FROM_CPU_1_MAP_REG,
    INTERRUPT_CORE0_CPU_INTR_FROM_CPU_2_MAP_REG,
    INTERRUPT_CORE0_CPU_INTR_FROM_CPU_3_MAP_REG
};
static volatile unsigned route[4], seen, causes[8];
static unsigned failures;
#define REG(address) (*(volatile uint32_t *)(uintptr_t)(address))
static void global_off(void) { __asm__ volatile("csrci mstatus, 8" ::: "memory"); }
static void global_on(void) { __asm__ volatile("csrsi mstatus, 8" ::: "memory"); }

__attribute__((interrupt("machine"), aligned(4))) static void trap(void)
{
    uint32_t cause;
    __asm__ volatile("csrr %0, mcause" : "=r"(cause));
    cause &= UINT32_C(0x7fffffff);
    if (seen < 8) causes[seen++] = cause;
    for (unsigned i=0;i<4;i++)
        if (route[i] == cause) REG(sources[i]) = 0;
}
static void print(const char *text)
{
    while (*text) REG(DR_REG_UART_BASE) = (uint8_t)*text++;
}
static void check(int passed, const char *name)
{
    print(passed ? "IRQ_CASE_PASS " : "IRQ_CASE_FAIL ");
    print(name);print("\n");if (!passed) failures++;
}
static void prepare(unsigned p5, unsigned p6, unsigned p7, unsigned p31, unsigned threshold)
{
    global_off();REG(INTERRUPT_CORE0_CPU_INT_ENABLE_REG)=0;
    for (unsigned i=0;i<4;i++) REG(sources[i])=0;
    route[0]=5;route[1]=6;route[2]=7;route[3]=31;
    for (unsigned i=0;i<4;i++) REG(maps[i])=route[i];
    REG(INTC_INT_PRIO_REG(5))=p5;REG(INTC_INT_PRIO_REG(6))=p6;
    REG(INTC_INT_PRIO_REG(7))=p7;REG(INTC_INT_PRIO_REG(31))=p31;
    REG(INTERRUPT_CORE0_CPU_INT_TYPE_REG)=0;
    REG(INTERRUPT_CORE0_CPU_INT_THRESH_REG)=threshold;
    seen=0;for (unsigned i=0;i<8;i++)causes[i]=0;
}
static void wait_for(unsigned count)
{
    for (volatile unsigned i=0;i<20000 && seen<count;i++) __asm__ volatile("nop");
}
void validation_main(void)
{
    global_off();failures=0;
    uintptr_t vector=(uintptr_t)trap;
    __asm__ volatile("csrw mtvec, %0" :: "r"(vector) : "memory");
    uint32_t mie=0xfff;
    __asm__ volatile("csrw mie, %0" :: "r"(mie) : "memory");

    prepare(1,2,0,0,1);
    REG(INTERRUPT_CORE0_CPU_INT_ENABLE_REG)=BIT(5)|BIT(6);
    REG(sources[0])=1;REG(sources[1])=1;
    global_on();wait_for(2);global_off();
    check(seen==2 && causes[0]==6 && causes[1]==5,"higher_priority_before_lower_id");

    prepare(2,2,0,0,1);
    REG(INTERRUPT_CORE0_CPU_INT_ENABLE_REG)=BIT(5)|BIT(6);
    REG(sources[0])=1;REG(sources[1])=1;
    global_on();wait_for(2);global_off();
    check(seen==2 && causes[0]==5 && causes[1]==6,"equal_priority_lowest_id_first");

    prepare(1,2,0,0,2);
    REG(INTERRUPT_CORE0_CPU_INT_ENABLE_REG)=BIT(5)|BIT(6);
    REG(sources[0])=1;REG(sources[1])=1;
    global_on();wait_for(2);global_off();
    int first=seen==1 && causes[0]==6;
    REG(INTERRUPT_CORE0_CPU_INT_THRESH_REG)=1;
    global_on();wait_for(2);global_off();
    check(first && seen==2 && causes[1]==5,"threshold_defers_asserted_level");

    prepare(0,0,0,0,0);
    REG(INTERRUPT_CORE0_CPU_INT_ENABLE_REG)=BIT(7);REG(sources[2])=1;
    global_on();wait_for(1);global_off();
    int zero_masked=seen==0;
    REG(INTC_INT_PRIO_REG(7))=1;
    global_on();wait_for(1);global_off();
    check(zero_masked && seen==1 && causes[0]==7,"priority_zero_always_masked");

    prepare(0,0,0,3,1);
    int readback=REG(INTC_INT_PRIO_REG(31))==3;
    REG(INTERRUPT_CORE0_CPU_INT_ENABLE_REG)=BIT(31);REG(sources[3])=1;
    global_on();wait_for(1);global_off();
    check(readback && seen==1 && causes[0]==31,"priority_register_and_irq31");

    prepare(1,3,0,0,1);
    REG(INTERRUPT_CORE0_CPU_INT_ENABLE_REG)=BIT(5)|BIT(6);
    REG(sources[0])=1;REG(sources[1])=1;REG(INTC_INT_PRIO_REG(5))=4;
    global_on();wait_for(2);global_off();
    check(seen==2 && causes[0]==5 && causes[1]==6,"pending_priority_reconfiguration");

    prepare(1,2,0,0,1);
    REG(INTERRUPT_CORE0_CPU_INT_ENABLE_REG)=BIT(5)|BIT(6);
    REG(sources[0])=1;REG(sources[1])=1;
    uint32_t pending=REG(INTERRUPT_CORE0_CPU_INT_EIP_STATUS_REG);
    REG(sources[0])=0;
    uint32_t remaining=REG(INTERRUPT_CORE0_CPU_INT_EIP_STATUS_REG);
    REG(INTERRUPT_CORE0_CPU_INT_THRESH_REG)=3;
    uint32_t masked=REG(INTERRUPT_CORE0_CPU_INT_EIP_STATUS_REG);
    REG(INTERRUPT_CORE0_CPU_INT_THRESH_REG)=1;
    REG(INTERRUPT_CORE0_CPU_INT_ENABLE_REG)=BIT(5);
    uint32_t disabled=REG(INTERRUPT_CORE0_CPU_INT_EIP_STATUS_REG);
    REG(INTERRUPT_CORE0_CPU_INT_ENABLE_REG)=BIT(5)|BIT(6)|BIT(7);
    uint32_t reenabled=REG(INTERRUPT_CORE0_CPU_INT_EIP_STATUS_REG);
    REG(INTC_INT_PRIO_REG(7))=1;REG(maps[1])=7;
    uint32_t remapped=REG(INTERRUPT_CORE0_CPU_INT_EIP_STATUS_REG);
    REG(maps[0])=7;REG(sources[0])=1;REG(sources[1])=0;
    uint32_t shared=REG(INTERRUPT_CORE0_CPU_INT_EIP_STATUS_REG);
    REG(sources[0])=0;
    uint32_t cleared=REG(INTERRUPT_CORE0_CPU_INT_EIP_STATUS_REG);
    check(pending==(BIT(5)|BIT(6)) && remaining==BIT(6) && masked==0 &&
          disabled==0 && reenabled==BIT(6) && remapped==BIT(7) &&
          shared==BIT(7) && cleared==0,"pending_status_register");

    REG(INTERRUPT_CORE0_CPU_INT_ENABLE_REG)=0;
    for(unsigned i=0;i<4;i++)REG(sources[i])=0;
    print(failures ? "IRQ_MATRIX_FAIL\n" : "IRQ_MATRIX_PASS\n");
    for(;;)__asm__ volatile("wfi");
}
