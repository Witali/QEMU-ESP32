/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include "esp8266/eagle_soc.h"
#include "esp8266/uart_register.h"

extern int ets_printf(const char *fmt, ...);
volatile uint32_t sdk_printf_done __attribute__((section(".mailbox"))) = 0;

void sdk_printf_main(void)
{
    WRITE_PERI_REG(UART_CLKDIV(0), 694);
    WRITE_PERI_REG(UART_CONF0(0), 0x1c);
    ets_printf("Hello world from ESP8266 SDK ets_printf!\n");
    ets_printf("decimal=%u signed=%d hex=%08x string=%s percent=%%\n",
               12345U, -7, 0x8266U, "ready");
    sdk_printf_done = 0x8266b001;
    for (;;) {
        __asm__ volatile("waiti 15");
    }
}
