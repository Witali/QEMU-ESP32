/*
 * ESP32 SoC and machine
 *
 * Copyright (c) 2019 Espressif Systems (Shanghai) Co. Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 or
 * (at your option) any later version.
 */

#include "qemu/osdep.h"
#include "qemu/log.h"
#include "hw/qdev-clock.h"
#include "qemu/error-report.h"
#include "qemu/units.h"
#include "qapi/error.h"
#include "qapi/visitor.h"
#include "hw/hw.h"
#include "hw/boards.h"
#include "hw/loader.h"
#include "hw/sysbus.h"
#include "hw/gpio/pcf8574.h"
#include "hw/gpio/pcf8575.h"
#include "hw/i2c/esp32_i2c.h"
#include "hw/xtensa/xtensa_memory.h"
#include "hw/misc/unimp.h"
#include "hw/irq.h"
#include "hw/i2c/i2c.h"
#include "hw/qdev-properties.h"
#include "hw/xtensa/esp32.h"
#include "hw/xtensa/esp32_cycles.h"
#include "sysemu/tcg.h"
#include "sysemu/cpu-timers.h"
#include "exec/replay-core.h"
#include "migration/blocker.h"
#include "hw/misc/ssi_psram.h"
#include "hw/sd/sd.h"
#include "hw/sd/dwc_sdmmc.h"
#include "hw/ssi/ssi.h"
#include "core-esp32/core-isa.h"
#include "qemu/datadir.h"
#include "sysemu/sysemu.h"
#include "sysemu/reset.h"
#include "sysemu/cpus.h"
#include "sysemu/runstate.h"
#include "sysemu/blockdev.h"
#include "sysemu/block-backend.h"
#include "exec/exec-all.h"
#include "net/net.h"
#include "elf.h"

#define TYPE_ESP32_SOC "xtensa.esp32"
#define ESP32_SOC(obj) OBJECT_CHECK(Esp32SocState, (obj), TYPE_ESP32_SOC)

#define TYPE_ESP32_CPU XTENSA_CPU_TYPE_NAME("esp32")



enum {
    ESP32_MEMREGION_IROM,
    ESP32_MEMREGION_DROM,
    ESP32_MEMREGION_DRAM,
    ESP32_MEMREGION_IRAM,
    ESP32_MEMREGION_ICACHE0,
    ESP32_MEMREGION_ICACHE1,
    ESP32_MEMREGION_RTCSLOW,
    ESP32_MEMREGION_RTCFAST_D,
    ESP32_MEMREGION_RTCFAST_I,
    ESP32_MEMREGION_FRAMEBUF,
};

static const struct MemmapEntry {
    hwaddr base;
    hwaddr size;
} esp32_memmap[] = {
    [ESP32_MEMREGION_DROM] = { 0x3ff90000, 0x10000 },
    [ESP32_MEMREGION_IROM] = { 0x40000000, 0x70000 },
    [ESP32_MEMREGION_DRAM] = { 0x3ffae000, 0x52000 },
    [ESP32_MEMREGION_IRAM] = { 0x40080000, 0x40000 },
    [ESP32_MEMREGION_ICACHE0] = { 0x40070000, 0x8000 },
    [ESP32_MEMREGION_ICACHE1] = { 0x40078000, 0x8000 },
    [ESP32_MEMREGION_RTCSLOW] = { 0x50000000, 0x2000 },
    [ESP32_MEMREGION_RTCFAST_I] = { 0x400C0000, 0x2000 },
    [ESP32_MEMREGION_RTCFAST_D] = { 0x3ff80000, 0x2000 },
    /* Virtual Framebuffer, used for the graphical interface */
    [ESP32_MEMREGION_FRAMEBUF] = { 0x20000000, ESP_RGB_MAX_VRAM_SIZE }
};


#define ESP32_SOC_RESET_PROCPU    0x1
#define ESP32_SOC_RESET_APPCPU    0x2
#define ESP32_SOC_RESET_PERIPH    0x4
#define ESP32_SOC_RESET_DIG       (ESP32_SOC_RESET_PROCPU | ESP32_SOC_RESET_APPCPU | ESP32_SOC_RESET_PERIPH)
#define ESP32_SOC_RESET_RTC       0x8
#define ESP32_SOC_RESET_ALL       (ESP32_SOC_RESET_RTC | ESP32_SOC_RESET_DIG)




static void remove_cpu_watchpoints(XtensaCPU* xcs)
{
    for (int i = 0; i < MAX_NDBREAK; ++i) {
        if (xcs->env.cpu_watchpoint[i]) {
            cpu_watchpoint_remove_by_ref(CPU(xcs), xcs->env.cpu_watchpoint[i]);
            xcs->env.cpu_watchpoint[i] = NULL;
        }
    }
}

static void esp32_dig_reset(void *opaque, int n, int level)
{
    Esp32SocState *s = ESP32_SOC(opaque);
    if (level) {
        esp32_dport_clear_ill_trap_state(&s->dport);
        s->requested_reset = ESP32_SOC_RESET_DIG;
        qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
    }
}

static void esp32_cpu_reset(void* opaque, int n, int level)
{
    Esp32SocState *s = ESP32_SOC(opaque);
    if (level) {
        s->requested_reset = (n == 0) ? ESP32_SOC_RESET_PROCPU : ESP32_SOC_RESET_APPCPU;
        /* Use different cause for APP CPU so that its reset doesn't cause QEMU to exit,
         * when -no-reboot option is given.
         */
        ShutdownCause cause = (n == 0) ? SHUTDOWN_CAUSE_GUEST_RESET : SHUTDOWN_CAUSE_SUBSYSTEM_RESET;
        s->rtc_cntl.reset_cause[n] = ESP32_SW_CPU_RESET;
        qemu_system_reset_request(cause);
    }
}

static void esp32_timg_cpu_reset(void* opaque, int n, int level)
{
    Esp32SocState *s = ESP32_SOC(opaque);
    if (level) {
        s->requested_reset = (n == 0) ? ESP32_SOC_RESET_PROCPU : ESP32_SOC_RESET_APPCPU;
        /* Use different cause for APP CPU so that its reset doesn't cause QEMU to exit,
         * when -no-reboot option is given.
         */
        ShutdownCause cause = (n == 0) ? SHUTDOWN_CAUSE_GUEST_RESET : SHUTDOWN_CAUSE_SUBSYSTEM_RESET;
        s->rtc_cntl.reset_cause[n] = ESP32_TGWDT_CPU_RESET;
        qemu_system_reset_request(cause);
    }
}

static void esp32_timg_sys_reset(void* opaque, int n, int level)
{
    Esp32SocState *s = ESP32_SOC(opaque);
    if (level) {
        esp32_dport_clear_ill_trap_state(&s->dport);
        s->requested_reset = ESP32_SOC_RESET_DIG;
        for (int i = 0; i < ESP32_CPU_COUNT; ++i) {
            s->rtc_cntl.reset_cause[i] = ESP32_TG0WDT_SYS_RESET + n;
        }
        qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
    }
}

static void esp32_soc_reset(DeviceState *dev)
{
    Esp32SocState *s = ESP32_SOC(dev);

    uint32_t strap_mode = s->gpio.strap_mode;

    bool flash_boot_mode = ((strap_mode & 0x10) || (strap_mode & 0x1f) == 0x0c);
    qemu_set_irq(qdev_get_gpio_in_named(DEVICE(&s->flash_enc), ESP32_FLASH_ENCRYPTION_DL_MODE_GPIO, 0), !flash_boot_mode);

    if (s->requested_reset == 0) {
        s->requested_reset = ESP32_SOC_RESET_ALL;
    }
    if (s->requested_reset & ESP32_SOC_RESET_RTC) {
        device_cold_reset(DEVICE(&s->rtc_cntl));
    }
    if (s->requested_reset & ESP32_SOC_RESET_PERIPH) {
        device_cold_reset(DEVICE(&s->dport));
        device_cold_reset(DEVICE(&s->intmatrix));
        device_cold_reset(DEVICE(&s->aes));
        device_cold_reset(DEVICE(&s->rsa));
        device_cold_reset(DEVICE(&s->gpio));
        for (int i = 0; i < ESP32_UART_COUNT; ++i) {
            device_cold_reset(DEVICE(&s->uart[i]));
        }
        for (int i = 0; i < ESP32_FRC_COUNT; ++i) {
            device_cold_reset(DEVICE(&s->frc_timer[i]));
        }
        for (int i = 0; i < ESP32_TIMG_COUNT; ++i) {
            device_cold_reset(DEVICE(&s->timg[i]));
        }
        s->timg[0].flash_boot_mode = flash_boot_mode;
        for (int i = 0; i < ESP32_SPI_COUNT; ++i) {
            device_cold_reset(DEVICE(&s->spi[i]));
        }
        for (int i = 0; i < ESP32_I2C_COUNT; i++) {
            device_cold_reset(DEVICE(&s->i2c[i]));
        }
        device_cold_reset(DEVICE(&s->twai));
        device_cold_reset(DEVICE(&s->efuse));
        if (s->eth) {
            device_cold_reset(s->eth);
        }

        device_cold_reset(DEVICE(&s->rgb));
        device_cold_reset(DEVICE(&s->i2s0));
    }
    if (s->requested_reset & ESP32_SOC_RESET_PROCPU) {
        s->inputs[0].in_ocd = 0;
        xtensa_select_static_vectors(&s->cpu[0].env, s->rtc_cntl.stat_vector_sel[0]);
        remove_cpu_watchpoints(&s->cpu[0]);
        cpu_reset(CPU(&s->cpu[0]));
        /* Silicon resets CPENABLE to 0xff; the Xtensa CPU reset leaves it at 0. */
        s->cpu[0].env.sregs[CPENABLE] = 0xff;
    }
    if (s->requested_reset & ESP32_SOC_RESET_APPCPU) {
        s->inputs[1].in_ocd = 0;
        xtensa_select_static_vectors(&s->cpu[1].env, s->rtc_cntl.stat_vector_sel[1]);
        remove_cpu_watchpoints(&s->cpu[1]);
        cpu_reset(CPU(&s->cpu[1]));
        s->cpu[1].env.sregs[CPENABLE] = 0xff;
    }
    s->requested_reset = 0;
}

static void esp32_cpu_stall(void* opaque, int n, int level)
{
    Esp32SocState *s = ESP32_SOC(opaque);

    bool stall;
    if (n == 0) {
        stall = s->rtc_cntl.cpu_stall_state[0];
    } else {
        stall = s->rtc_cntl.cpu_stall_state[1] || s->dport.appcpu_stall_state || (!s->dport.appcpu_clkgate_state);
    }

    if (stall != s->cpu[n].env.runstall) {
        if (!stall) {
            /* A halt the core never got to take must not stop it again. */
            cpu_reset_interrupt(CPU(&s->cpu[n]), CPU_INTERRUPT_HALT);
        }
        xtensa_runstall(&s->cpu[n].env, stall);
    }
}

static void esp32_clk_update(void* opaque, int n, int level)
{
    Esp32SocState *s = ESP32_SOC(opaque);
    if (!level) {
        return;
    }

    /* APB clock */
    uint32_t apb_clk_freq, cpu_clk_freq;
    if (s->rtc_cntl.soc_clk == ESP32_SOC_CLK_PLL) {
        const uint32_t cpu_clk_mul[] = {1, 2, 3};
        apb_clk_freq = s->rtc_cntl.pll_apb_freq;
        cpu_clk_freq = cpu_clk_mul[s->dport.cpuperiod_sel] * apb_clk_freq;
    } else {
        apb_clk_freq = s->rtc_cntl.xtal_apb_freq;
        cpu_clk_freq = apb_clk_freq;
    }
    if (esp32_cycles_enabled) {
        for (unsigned i = 0; i < ESP32_FRC_COUNT; ++i) {
            esp32_frc_timer_rebase_apb(&s->frc_timer[i], apb_clk_freq);
        }
        for (unsigned i = 0; i < ESP32_TIMG_COUNT; ++i) {
            esp32_timg_rebase_apb(&s->timg[i], apb_clk_freq);
        }
    } else {
        qdev_prop_set_int32(DEVICE(&s->frc_timer), "apb_freq", apb_clk_freq);
        qdev_prop_set_int32(DEVICE(&s->timg[0]), "apb_freq", apb_clk_freq);
        qdev_prop_set_int32(DEVICE(&s->timg[1]), "apb_freq", apb_clk_freq);
    }
    clock_update_hz(s->cpu_clk, cpu_clk_freq);
}

static void esp32_soc_add_periph_device(MemoryRegion *dest, void* dev, hwaddr dport_base_addr)
{
    MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(dev), 0);
    memory_region_add_subregion_overlap(dest, dport_base_addr, mr, 0);
    MemoryRegion *mr_apb = g_new(MemoryRegion, 1);
    char *name = g_strdup_printf("mr-apb-0x%08x", (uint32_t) dport_base_addr);
    memory_region_init_alias(mr_apb, OBJECT(dev), name, mr, 0, memory_region_size(mr));
    memory_region_add_subregion_overlap(dest, dport_base_addr - DR_REG_DPORT_APB_BASE + APB_REG_BASE, mr_apb, 0);
    g_free(name);
}

static void esp32_soc_add_unimp_device(MemoryRegion *dest, const char* name, hwaddr dport_base_addr, size_t size)
{
    create_unimplemented_device(name, dport_base_addr, size);
    char * name_apb = g_strdup_printf("%s-apb", name);
    create_unimplemented_device(name_apb, dport_base_addr - DR_REG_DPORT_APB_BASE + APB_REG_BASE, size);
    g_free(name_apb);
}

static void esp32_soc_realize(DeviceState *dev, Error **errp)
{
    Esp32SocState *s = ESP32_SOC(dev);
    MachineState *ms = MACHINE(qdev_get_machine());

    const struct MemmapEntry *memmap = esp32_memmap;
    MemoryRegion *sys_mem = get_system_memory();

    MemoryRegion *dram = g_new(MemoryRegion, 1);
    MemoryRegion *iram = g_new(MemoryRegion, 1);
    MemoryRegion *icache0 = g_new(MemoryRegion, 1);
    MemoryRegion *icache1 = g_new(MemoryRegion, 1);
    MemoryRegion *rtcslow = g_new(MemoryRegion, 1);
    MemoryRegion *rtcfast_i = g_new(MemoryRegion, 1);
    MemoryRegion *rtcfast_d = g_new(MemoryRegion, 1);

    for (int i = 0; i < ms->smp.cpus; ++i) {
        assert(i >= 0 && i <= 9);
        MemoryRegion *drom = g_new(MemoryRegion, 1);
        MemoryRegion *irom = g_new(MemoryRegion, 1);

        char name[18];
        snprintf(name, sizeof(name), "esp32.irom.cpu%d", i);
        memory_region_init_rom(irom, NULL, name,
                            memmap[ESP32_MEMREGION_IROM].size, &error_fatal);
        memory_region_add_subregion(&s->cpu_specific_mem[i], memmap[ESP32_MEMREGION_IROM].base, irom);
        if (esp32_cycles_enabled) {
            esp32_cycles_set_rom(i, memory_region_get_ram_ptr(irom),
                                 memmap[ESP32_MEMREGION_IROM].base,
                                 memmap[ESP32_MEMREGION_IROM].size);
        }


        snprintf(name, sizeof(name), "esp32.drom.cpu%d", i);
        memory_region_init_alias(drom, NULL, name, irom, 0x60000, memmap[ESP32_MEMREGION_DROM].size);
        memory_region_add_subregion(&s->cpu_specific_mem[i], memmap[ESP32_MEMREGION_DROM].base, drom);
    }

    memory_region_init_ram(dram, NULL, "esp32.dram",
                           memmap[ESP32_MEMREGION_DRAM].size, &error_fatal);
    memory_region_add_subregion(sys_mem, memmap[ESP32_MEMREGION_DRAM].base, dram);

    memory_region_init_ram(iram, NULL, "esp32.iram",
                           memmap[ESP32_MEMREGION_IRAM].size, &error_fatal);
    memory_region_add_subregion(sys_mem, memmap[ESP32_MEMREGION_IRAM].base, iram);

    memory_region_init_ram(icache0, NULL, "esp32.icache0",
                           memmap[ESP32_MEMREGION_ICACHE0].size, &error_fatal);
    memory_region_add_subregion(sys_mem, memmap[ESP32_MEMREGION_ICACHE0].base, icache0);

    memory_region_init_ram(icache1, NULL, "esp32.icache1",
                           memmap[ESP32_MEMREGION_ICACHE1].size, &error_fatal);
    memory_region_add_subregion(sys_mem, memmap[ESP32_MEMREGION_ICACHE1].base, icache1);

    memory_region_init_ram(rtcslow, NULL, "esp32.rtcslow",
                           memmap[ESP32_MEMREGION_RTCSLOW].size, &error_fatal);
    memory_region_add_subregion(sys_mem, memmap[ESP32_MEMREGION_RTCSLOW].base, rtcslow);

    /* RTC Fast memory is only accessible by the PRO CPU */

    memory_region_init_ram(rtcfast_i, NULL, "esp32.rtcfast_i",
                           memmap[ESP32_MEMREGION_RTCSLOW].size, &error_fatal);
    memory_region_add_subregion(&s->cpu_specific_mem[0], memmap[ESP32_MEMREGION_RTCFAST_I].base, rtcfast_i);

    memory_region_init_alias(rtcfast_d, NULL, "esp32.rtcfast_d", rtcfast_i, 0, memmap[ESP32_MEMREGION_RTCFAST_D].size);
    memory_region_add_subregion(&s->cpu_specific_mem[0], memmap[ESP32_MEMREGION_RTCFAST_D].base, rtcfast_d);

    for (int i = 0; i < ms->smp.cpus; ++i) {
        qdev_realize(DEVICE(&s->cpu[i]), NULL, &error_fatal);
    }

    qdev_realize(DEVICE(&s->dport), &s->periph_bus, &error_fatal);
    MemoryRegion* dport_mem = sysbus_mmio_get_region(SYS_BUS_DEVICE(&s->dport), 0);

    memory_region_add_subregion(sys_mem, DR_REG_DPORT_BASE, dport_mem);
    qdev_connect_gpio_out_named(DEVICE(&s->dport), ESP32_DPORT_APPCPU_RESET_GPIO, 0,
                                qdev_get_gpio_in_named(dev, ESP32_RTC_CPU_RESET_GPIO, 1));
    qdev_connect_gpio_out_named(DEVICE(&s->dport), ESP32_DPORT_APPCPU_STALL_GPIO, 0,
                                qdev_get_gpio_in_named(dev, ESP32_RTC_CPU_STALL_GPIO, 1));
    qdev_connect_gpio_out_named(DEVICE(&s->dport), ESP32_DPORT_CLK_UPDATE_GPIO, 0,
                                qdev_get_gpio_in_named(dev, ESP32_RTC_CLK_UPDATE_GPIO, 0));

    for (int i = 0; i < ESP32_CPU_COUNT; ++i) {
        char name[16];
        snprintf(name, sizeof(name), "cpu%d", i);
        object_property_set_link(OBJECT(&s->intmatrix), name, OBJECT(qemu_get_cpu(i)), &error_abort);
    }
    qdev_realize(DEVICE(&s->intmatrix), &s->periph_bus, &error_fatal);
    DeviceState* intmatrix_dev = DEVICE(&s->intmatrix);
    memory_region_add_subregion_overlap(dport_mem, ESP32_DPORT_PRO_INTMATRIX_BASE, sysbus_mmio_get_region(SYS_BUS_DEVICE(&s->intmatrix), 0), -1);
    memory_region_add_subregion_overlap(dport_mem, ESP32_INT_MATRIX_STATUS_OFFSET,
        sysbus_mmio_get_region(SYS_BUS_DEVICE(&s->intmatrix), 1), -1);

    bool init_cache_err = false;
    if (s->dport.flash_blk) {
        for (int i = 0; i < ESP32_CPU_COUNT; ++i) {
            Esp32CacheRegionState *drom0 = &s->dport.cache_state[i].drom0;
            memory_region_add_subregion_overlap(&s->cpu_specific_mem[i], drom0->base, &drom0->illegal_access_trap_mem, -2);
            memory_region_add_subregion_overlap(&s->cpu_specific_mem[i], drom0->base, &drom0->mem, -1);
            Esp32CacheRegionState *iram0 = &s->dport.cache_state[i].iram0;
            memory_region_add_subregion_overlap(&s->cpu_specific_mem[i], iram0->base, &iram0->illegal_access_trap_mem, -2);
            memory_region_add_subregion_overlap(&s->cpu_specific_mem[i], iram0->base, &iram0->mem, -1);
        }
        init_cache_err = true;
    }
    if (s->dport.has_psram) {
        for (int i = 0; i < ESP32_CPU_COUNT; ++i) {
            Esp32CacheRegionState *dram1 = &s->dport.cache_state[i].dram1;
            memory_region_add_subregion_overlap(&s->cpu_specific_mem[i], dram1->base, &dram1->illegal_access_trap_mem, -2);
            memory_region_add_subregion_overlap(&s->cpu_specific_mem[i], dram1->base, &dram1->mem, -1);
        }
        init_cache_err = true;
    }
    if (init_cache_err) {
        qdev_connect_gpio_out_named(DEVICE(&s->dport), ESP32_DPORT_CACHE_ILL_IRQ_GPIO, 0,
                                    qdev_get_gpio_in(DEVICE(&s->intmatrix), ETS_CACHE_IA_INTR_SOURCE));
    }

    int n_crosscore_irqs = ESP32_DPORT_CROSSCORE_INT_COUNT;
    object_property_set_int(OBJECT(&s->crosscore_int), "n_irqs", n_crosscore_irqs, &error_abort);
    qdev_realize(DEVICE(&s->crosscore_int), &s->periph_bus, &error_fatal);
    memory_region_add_subregion_overlap(dport_mem, ESP32_DPORT_CROSSCORE_INT_BASE, &s->crosscore_int.iomem, -1);

    for (int index = 0; index < ESP32_DPORT_CROSSCORE_INT_COUNT; ++index) {
        qemu_irq target = qdev_get_gpio_in(DEVICE(&s->intmatrix), ETS_FROM_CPU_INTR0_SOURCE + index);
        assert(target);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->crosscore_int), index, target);
    }

    qdev_realize(DEVICE(&s->rsa), &s->periph_bus, &error_fatal);
    esp32_soc_add_periph_device(sys_mem, &s->rsa, DR_REG_RSA_BASE);

    qdev_realize(DEVICE(&s->sha), &s->periph_bus, &error_fatal);
    esp32_soc_add_periph_device(sys_mem, &s->sha, DR_REG_SHA_BASE);

    qdev_realize(DEVICE(&s->aes), &s->periph_bus, &error_fatal);
    esp32_soc_add_periph_device(sys_mem, &s->aes, DR_REG_AES_BASE);

    qdev_realize(DEVICE(&s->ledc), &s->periph_bus, &error_fatal);
    esp32_soc_add_periph_device(sys_mem, &s->ledc, DR_REG_LEDC_BASE);

    qdev_realize(DEVICE(&s->rtc_cntl), &s->rtc_bus, &error_fatal);
    esp32_soc_add_periph_device(sys_mem, &s->rtc_cntl, DR_REG_RTCCNTL_BASE);

    qdev_connect_gpio_out_named(DEVICE(&s->rtc_cntl), ESP32_RTC_DIG_RESET_GPIO, 0,
                                qdev_get_gpio_in_named(dev, ESP32_RTC_DIG_RESET_GPIO, 0));
    qdev_connect_gpio_out_named(DEVICE(&s->rtc_cntl), ESP32_RTC_CLK_UPDATE_GPIO, 0,
                                qdev_get_gpio_in_named(dev, ESP32_RTC_CLK_UPDATE_GPIO, 0));
    for (int i = 0; i < ms->smp.cpus; ++i) {
        qdev_connect_gpio_out_named(DEVICE(&s->rtc_cntl), ESP32_RTC_CPU_RESET_GPIO, i,
                                    qdev_get_gpio_in_named(dev, ESP32_RTC_CPU_RESET_GPIO, i));
        qdev_connect_gpio_out_named(DEVICE(&s->rtc_cntl), ESP32_RTC_CPU_STALL_GPIO, i,
                                    qdev_get_gpio_in_named(dev, ESP32_RTC_CPU_STALL_GPIO, i));
    }

    qdev_realize(DEVICE(&s->gpio), &s->periph_bus, &error_fatal);
    esp32_soc_add_periph_device(sys_mem, &s->gpio, DR_REG_GPIO_BASE);

    for (int i = 0; i < ESP32_UART_COUNT; ++i) {
        const hwaddr uart_base[] = {DR_REG_UART_BASE, DR_REG_UART1_BASE, DR_REG_UART2_BASE};
        qdev_realize(DEVICE(&s->uart[i]), &s->periph_bus, &error_fatal);
        esp32_soc_add_periph_device(sys_mem, &s->uart[i], uart_base[i]);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->uart[i]), 0,
                           qdev_get_gpio_in(intmatrix_dev, ETS_UART0_INTR_SOURCE + i));
    }

    for (int i = 0; i < ESP32_FRC_COUNT; ++i) {
        qdev_realize(DEVICE(&s->frc_timer[i]), &s->periph_bus, &error_fatal);

        esp32_soc_add_periph_device(sys_mem, &s->frc_timer[i], DR_REG_FRC_TIMER_BASE + i * ESP32_FRC_TIMER_STRIDE);

        sysbus_connect_irq(SYS_BUS_DEVICE(&s->frc_timer[i]), 0,
                           qdev_get_gpio_in(intmatrix_dev, ETS_TIMER1_INTR_SOURCE + i));
    }

    for (int i = 0; i < ESP32_TIMG_COUNT; ++i) {
        s->timg[i].id = i;

        const hwaddr timg_base[] = {DR_REG_TIMERGROUP0_BASE, DR_REG_TIMERGROUP1_BASE};
        qdev_realize(DEVICE(&s->timg[i]), &s->periph_bus, &error_fatal);

        esp32_soc_add_periph_device(sys_mem, &s->timg[i], timg_base[i]);

        int timg_level_int[] = { ETS_TG0_T0_LEVEL_INTR_SOURCE, ETS_TG1_T0_LEVEL_INTR_SOURCE };
        int timg_edge_int[] = { ETS_TG0_T0_EDGE_INTR_SOURCE, ETS_TG1_T0_EDGE_INTR_SOURCE };
        for (Esp32TimgInterruptType it = TIMG_T0_INT; it < TIMG_INT_MAX; ++it) {
            sysbus_connect_irq(SYS_BUS_DEVICE(&s->timg[i]), it, qdev_get_gpio_in(intmatrix_dev, timg_level_int[i] + it));
            sysbus_connect_irq(SYS_BUS_DEVICE(&s->timg[i]), TIMG_INT_MAX + it, qdev_get_gpio_in(intmatrix_dev, timg_edge_int[i] + it));
        }

        qdev_connect_gpio_out_named(DEVICE(&s->timg[i]), ESP32_TIMG_WDT_CPU_RESET_GPIO, 0,
                                    qdev_get_gpio_in_named(dev, ESP32_TIMG_WDT_CPU_RESET_GPIO, i));
        qdev_connect_gpio_out_named(DEVICE(&s->timg[i]), ESP32_TIMG_WDT_SYS_RESET_GPIO, 0,
                                    qdev_get_gpio_in_named(dev, ESP32_TIMG_WDT_SYS_RESET_GPIO, i));
    }
    s->timg[0].wdt_en_at_reset = true;

    for (int i = 0; i < ESP32_SPI_COUNT; ++i) {
        const hwaddr spi_base[] = {
            DR_REG_SPI0_BASE, DR_REG_SPI1_BASE, DR_REG_SPI2_BASE, DR_REG_SPI3_BASE
        };
        if (s->gpio.matrix_enabled && i>=2) {
            DEVICE(&s->spi[i])->id = g_strdup_printf("spi%d",i);
            qdev_realize(DEVICE(&s->spi[i]),sysbus_get_default(),&error_fatal);
        } else qdev_realize(DEVICE(&s->spi[i]),&s->periph_bus,&error_fatal);

        esp32_soc_add_periph_device(sys_mem, &s->spi[i], spi_base[i]);

        sysbus_connect_irq(SYS_BUS_DEVICE(&s->spi[i]), 0,
                           qdev_get_gpio_in(intmatrix_dev, ETS_SPI0_INTR_SOURCE + i));
    }

    for (int i = 0; i < ESP32_I2C_COUNT; i++) {
        const hwaddr i2c_base[] = {
            DR_REG_I2C_EXT_BASE, DR_REG_I2C1_EXT_BASE
        };
        if (s->gpio.matrix_enabled) {
            DEVICE(&s->i2c[i])->id = g_strdup_printf("i2c%d",i);
            qdev_realize(DEVICE(&s->i2c[i]),sysbus_get_default(),&error_fatal);
        } else qdev_realize(DEVICE(&s->i2c[i]),&s->periph_bus,&error_fatal);

        esp32_soc_add_periph_device(sys_mem, &s->i2c[i], i2c_base[i]);

        sysbus_connect_irq(SYS_BUS_DEVICE(&s->i2c[i]), 0,
                           qdev_get_gpio_in(intmatrix_dev, ETS_I2C_EXT0_INTR_SOURCE + i));
    }

    /* TWAI model passes intmatrix IRQs to the SJA1000 controller model
     * in realize function. That means that irq linking MUST be
     * performed before realization of TWAI peripheral.
     */
    qdev_realize(DEVICE(&s->twai), &s->periph_bus, &error_fatal);
    esp32_soc_add_periph_device(sys_mem, &s->twai, DR_REG_CAN_BASE); 
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->twai), 0,
                       qdev_get_gpio_in(intmatrix_dev, ETS_CAN_INTR_SOURCE));

    qdev_realize(DEVICE(&s->rng), &s->periph_bus, &error_fatal);
    esp32_soc_add_periph_device(sys_mem, &s->rng, ESP32_RNG_BASE);

    qdev_realize(DEVICE(&s->efuse), &s->periph_bus, &error_fatal);
    esp32_soc_add_periph_device(sys_mem, &s->efuse, DR_REG_EFUSE_BASE);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->efuse), 0,
                       qdev_get_gpio_in(intmatrix_dev, ETS_EFUSE_INTR_SOURCE));

    qdev_realize(DEVICE(&s->flash_enc), &s->periph_bus, &error_abort);
    esp32_soc_add_periph_device(sys_mem, &s->flash_enc, DR_REG_SPI_ENCRYPT_BASE);

    qdev_connect_gpio_out_named(DEVICE(&s->efuse), ESP32_EFUSE_UPDATE_GPIO, 0,
                                qdev_get_gpio_in_named(DEVICE(&s->flash_enc), ESP32_FLASH_ENCRYPTION_EFUSE_UPDATE_GPIO, 0));
    qdev_connect_gpio_out_named(DEVICE(&s->dport), ESP32_DPORT_FLASH_ENC_EN_GPIO, 0,
                                qdev_get_gpio_in_named(DEVICE(&s->flash_enc), ESP32_FLASH_ENCRYPTION_ENC_EN_GPIO, 0));
    qdev_connect_gpio_out_named(DEVICE(&s->dport), ESP32_DPORT_FLASH_DEC_EN_GPIO, 0,
                                qdev_get_gpio_in_named(DEVICE(&s->flash_enc), ESP32_FLASH_ENCRYPTION_DEC_EN_GPIO, 0));

    qdev_realize(DEVICE(&s->sdmmc), &s->periph_bus, &error_abort);
    esp32_soc_add_periph_device(sys_mem, &s->sdmmc, DR_REG_SDMMC_BASE);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->sdmmc), 0,
                       qdev_get_gpio_in(intmatrix_dev, ETS_SDIO_HOST_INTR_SOURCE));

    qdev_realize(DEVICE(&s->analog_i2c), &s->periph_bus, &error_fatal);
    esp32_soc_add_periph_device(
        sys_mem, &s->analog_i2c, DR_REG_ANA_BASE);

    qdev_realize(DEVICE(&s->i2s0), &s->periph_bus, &error_fatal);
    qdev_connect_gpio_out_named(DEVICE(&s->dport),
                               ESP32_DPORT_I2S0_RESET_GPIO, 0,
                               qdev_get_gpio_in_named(DEVICE(&s->i2s0),
                                                     "peripheral-reset", 0));
    esp32_soc_add_periph_device(sys_mem, &s->i2s0, DR_REG_I2S_BASE);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->i2s0), 0,
                       qdev_get_gpio_in(intmatrix_dev,
                                       ETS_I2S0_INTR_SOURCE));

    /* Provide internal RAM MemoryRegion to the virtual RGB display */
    s->rgb.intram = dram;
    qdev_prop_set_bit(DEVICE(&s->rgb), "console-enabled", s->rgb_enabled);
    qdev_realize(DEVICE(&s->rgb), &s->periph_bus, &error_abort);
    esp32_soc_add_periph_device(sys_mem, &s->rgb, DR_REG_FRAMEBUF_BASE);
    memory_region_add_subregion_overlap(
        sys_mem, esp32_memmap[ESP32_MEMREGION_FRAMEBUF].base,
        &s->rgb.vram, 0);

    esp32_soc_add_unimp_device(sys_mem, "esp32.rtcio", DR_REG_RTCIO_BASE, 0x400);
    esp32_soc_add_unimp_device(sys_mem, "esp32.rtcio", DR_REG_SENS_BASE, 0x400);
    esp32_soc_add_unimp_device(sys_mem, "esp32.iomux", DR_REG_IO_MUX_BASE, 0x2000);
    esp32_soc_add_unimp_device(sys_mem, "esp32.hinf", DR_REG_HINF_BASE, 0x1000);
    esp32_soc_add_unimp_device(sys_mem, "esp32.slc", DR_REG_SLC_BASE, 0x1000);
    esp32_soc_add_unimp_device(sys_mem, "esp32.slchost", DR_REG_SLCHOST_BASE, 0x1000);
    esp32_soc_add_unimp_device(sys_mem, "esp32.apbctrl", DR_REG_APB_CTRL_BASE, 0x1000);
    esp32_soc_add_unimp_device(sys_mem, "esp32.i2s1", DR_REG_I2S1_BASE, 0x1000);
    esp32_soc_add_unimp_device(sys_mem, "esp32.rmt", DR_REG_RMT_BASE, 0x1000);
    esp32_soc_add_unimp_device(sys_mem, "esp32.pcnt", DR_REG_PCNT_BASE, 0x1000);

    /* Emulation of a fake register used to mark that the chip is run via QEMU */
    MemoryRegion *apbctrl_mem = g_new(MemoryRegion, 1);
    memory_region_init_ram(apbctrl_mem, NULL, "esp32.apbctrl_date_reg", 8 /* bytes */, &error_fatal);

    /* This register is not used in the real hardware (hardwired to 0), but is still accesible, reading
     * it won't trigger an exception, so we can override it */
    const hwaddr apb_ctrl_emu_reg = DR_REG_APB_CTRL_BASE + 0x78;
    /* Store "QEMU" as a 32-bit value */
    const uint32_t apb_ctrl_emu_val = 0x51454d55;
    /* The memory region must be added before writing to the CPU memory */
    memory_region_add_subregion(sys_mem, apb_ctrl_emu_reg, apbctrl_mem);
    cpu_physical_memory_write(apb_ctrl_emu_reg, &apb_ctrl_emu_val, 4);

    /* Emulation of APB_CTRL_DATE_REG, needed for ECO3 revision detection.
     * This is a small hack to avoid creating a whole new device just to emulate one
     * register.
     */
    const hwaddr apb_ctrl_date_reg = DR_REG_APB_CTRL_BASE + 0x7c;
    uint32_t apb_ctrl_date_reg_val = 0x16042000 | 0x80000000;  /* MSB indicates ECO3 silicon revision */
    cpu_physical_memory_write(apb_ctrl_date_reg, &apb_ctrl_date_reg_val, 4);

    qemu_register_reset((QEMUResetHandler*) esp32_soc_reset, dev);
}

static void esp32_impwire(void *opaque, int n, int level)
{
    XtensaLX6Inputs *inputs = XTENSA_CPU(opaque)->env.ext;

    if (level) {
        qatomic_or(&inputs->impwire, 1u << n);
    } else {
        qatomic_and(&inputs->impwire, ~(1u << n));
    }
}

static void esp32_ocd_mode(void *opaque, int n, int level)
{
    XtensaLX6Inputs *inputs = XTENSA_CPU(opaque)->env.ext;

    qatomic_set(&inputs->in_ocd, !!level);
}

static void esp32_soc_init(Object *obj)
{
    Esp32SocState *s = ESP32_SOC(obj);
    MachineState *ms = MACHINE(qdev_get_machine());
    char name[16];

    MemoryRegion *system_memory = get_system_memory();

    qbus_init(&s->periph_bus, sizeof(s->periph_bus),
                        TYPE_SYSTEM_BUS, DEVICE(s), "esp32-periph-bus");
    qbus_init(&s->rtc_bus, sizeof(s->rtc_bus),
                        TYPE_SYSTEM_BUS, DEVICE(s), "esp32-rtc-bus");

    for (int i = 0; i < ms->smp.cpus; ++i) {
        snprintf(name, sizeof(name), "cpu%d", i);
        object_initialize_child(obj, name, &s->cpu[i], TYPE_ESP32_CPU);
        s->cpu[i].env.ext = &s->inputs[i];
        qdev_init_gpio_in_named(DEVICE(&s->cpu[i]), esp32_impwire,
                                "impwire", 32);
        qdev_init_gpio_in_named(DEVICE(&s->cpu[i]), esp32_ocd_mode,
                                "ocd-mode", 1);

        const uint32_t cpuid[ESP32_CPU_COUNT] = { 0xcdcd, 0xabab };
        s->cpu[i].env.sregs[PRID] = cpuid[i];

        if (i == 0) {
            s->cpu_clk = clock_new(obj, "cpu-clk");
            clock_set_hz(s->cpu_clk, clock_get_hz(s->cpu[0].clock));
        }
        qdev_connect_clock_in(DEVICE(&s->cpu[i]), "clk-in", s->cpu_clk);

        snprintf(name, sizeof(name), "cpu%d-mem", i);
        memory_region_init(&s->cpu_specific_mem[i], NULL, name, UINT32_MAX);

        CPUState* cs = CPU(&s->cpu[i]);
        cs->num_ases = 1;
        cpu_address_space_init(cs, 0, "cpu-memory", &s->cpu_specific_mem[i]);

        MemoryRegion *cpu_view_sysmem = g_new(MemoryRegion, 1);
        snprintf(name, sizeof(name), "cpu%d-sysmem", i);
        memory_region_init_alias(cpu_view_sysmem, NULL, name, system_memory, 0, UINT32_MAX);
        memory_region_add_subregion_overlap(&s->cpu_specific_mem[i], 0, cpu_view_sysmem, 0);
        cs->memory = &s->cpu_specific_mem[i];
    }

    for (int i = 0; i < ESP32_UART_COUNT; ++i) {
        snprintf(name, sizeof(name), "uart%d", i);
        object_initialize_child(obj, name, &s->uart[i], TYPE_ESP32_UART);
    }

    object_property_add_alias(obj, "serial0", OBJECT(&s->uart[0]), "chardev");
    object_property_add_alias(obj, "serial1", OBJECT(&s->uart[1]), "chardev");
    object_property_add_alias(obj, "serial2", OBJECT(&s->uart[2]), "chardev");

    object_initialize_child(obj, "gpio", &s->gpio, TYPE_ESP32_GPIO);

    object_initialize_child(obj, "dport", &s->dport, TYPE_ESP32_DPORT);

    object_initialize_child(obj, "intmatrix", &s->intmatrix, TYPE_ESP32_INTMATRIX);

    object_initialize_child(obj, "crosscore_int", &s->crosscore_int, TYPE_ESP32_CROSSCORE_INT);

    object_initialize_child(obj, "rtc_cntl", &s->rtc_cntl, TYPE_ESP32_RTC_CNTL);

    for (int i = 0; i < ESP32_FRC_COUNT; ++i) {
        snprintf(name, sizeof(name), "frc%d", i);
        object_initialize_child(obj, name, &s->frc_timer[i], TYPE_ESP32_FRC_TIMER);
    }

    for (int i = 0; i < ESP32_TIMG_COUNT; ++i) {
        snprintf(name, sizeof(name), "timg%d", i);
        object_initialize_child(obj, name, &s->timg[i], TYPE_ESP32_TIMG);
    }

    for (int i = 0; i < ESP32_SPI_COUNT; ++i) {
        snprintf(name, sizeof(name), "spi%d", i);
        object_initialize_child(obj, name, &s->spi[i], TYPE_ESP32_SPI);
    }

    for (int i = 0; i < ESP32_I2C_COUNT; ++i) {
        snprintf(name, sizeof(name), "i2c%d", i);
        object_initialize_child(obj, name, &s->i2c[i], TYPE_ESP32_I2C);
    }

    object_initialize_child(obj, "twai", &s->twai, TYPE_ESP32_TWAI);

    object_initialize_child(obj, "rng", &s->rng, TYPE_ESP32_RNG);

    object_initialize_child(obj, "sha", &s->sha, TYPE_ESP32_SHA);

    object_initialize_child(obj, "aes", &s->aes, TYPE_ESP32_AES);

    object_initialize_child(obj, "ledc", &s->ledc, TYPE_ESP32_LEDC);

    object_initialize_child(obj, "rsa", &s->rsa, TYPE_ESP32_RSA);

    object_initialize_child(obj, "efuse", &s->efuse, TYPE_ESP32_EFUSE);

    object_initialize_child(obj, "flash_enc", &s->flash_enc, TYPE_ESP32_FLASH_ENCRYPTION);

    object_initialize_child(obj, "sdmmc", &s->sdmmc, TYPE_DWC_SDMMC);

    object_initialize_child(obj, "rgb", &s->rgb, TYPE_ESP_RGB);
    object_initialize_child(
        obj, "analog-i2c", &s->analog_i2c, TYPE_ESP32_ANALOG_I2C);
    object_initialize_child(obj, "i2s0", &s->i2s0, TYPE_ESP32_I2S_DAC);

    qdev_init_gpio_in_named(DEVICE(s), esp32_dig_reset, ESP32_RTC_DIG_RESET_GPIO, 1);
    qdev_init_gpio_in_named(DEVICE(s), esp32_cpu_reset, ESP32_RTC_CPU_RESET_GPIO, ESP32_CPU_COUNT);
    qdev_init_gpio_in_named(DEVICE(s), esp32_cpu_stall, ESP32_RTC_CPU_STALL_GPIO, ESP32_CPU_COUNT);
    qdev_init_gpio_in_named(DEVICE(s), esp32_clk_update, ESP32_RTC_CLK_UPDATE_GPIO, 1);
    qdev_init_gpio_in_named(DEVICE(s), esp32_timg_cpu_reset, ESP32_TIMG_WDT_CPU_RESET_GPIO, 2);
    qdev_init_gpio_in_named(DEVICE(s), esp32_timg_sys_reset, ESP32_TIMG_WDT_SYS_RESET_GPIO, 2);
}

static Property esp32_soc_properties[] = {
    DEFINE_PROP_BOOL("rgb-enabled", Esp32SocState, rgb_enabled, true),
    DEFINE_PROP_END_OF_LIST(),
};

static void esp32_soc_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = esp32_soc_realize;
    device_class_set_props(dc, esp32_soc_properties);
}

static const TypeInfo esp32_soc_info = {
    .name = TYPE_ESP32_SOC,
    .parent = TYPE_DEVICE,
    .instance_size = sizeof(Esp32SocState),
    .instance_init = esp32_soc_init,
    .class_init = esp32_soc_class_init
};

static void esp32_soc_register_types(void)
{
    type_register_static(&esp32_soc_info);
}

type_init(esp32_soc_register_types)


static uint64_t translate_phys_addr(void *opaque, uint64_t addr)
{
    XtensaCPU *cpu = opaque;

    return cpu_get_phys_page_debug(CPU(cpu), addr);
}


struct Esp32MachineState {
    MachineState parent;

    Esp32SocState esp32;
    DeviceState *flash_dev;
    bool sdspi;
    bool sdspi_timing;
    bool flash_cache_timing;
    uint64_t flash_cache_refill_ns;
    bool st7789;
    bool st7789_square;
    bool ili9341;
    bool pcf8574_buttons;
    uint32_t pcf8574_addr;
    bool pcf8575_buttons;
    uint32_t pcf8575_addr;
    uint32_t lcd_rotation;
    bool modular;
    uint32_t dac_volume;
    uint32_t dac_rate;
};
#define TYPE_ESP32_MACHINE MACHINE_TYPE_NAME("esp32")

OBJECT_DECLARE_SIMPLE_TYPE(Esp32MachineState, ESP32_MACHINE)


static void esp32_machine_init_spi_flash(Esp32SocState *ss, BlockBackend* blk)
{
    /* "main" flash chip is attached to SPI1, CS0 */
    DeviceState *spi_master = DEVICE(&ss->spi[1]);
    BusState* spi_bus = qdev_get_child_bus(spi_master, "spi");

    /* select the flash chip based on the image size */
    int64_t image_size = blk_getlength(blk);
    const char* flash_chip_model = NULL;
    switch (image_size) {
        case 2 * 1024 * 1024: flash_chip_model = "w25x16"; break;
        case 4 * 1024 * 1024: flash_chip_model = "gd25q32"; break;
        case 8 * 1024 * 1024: flash_chip_model = "gd25q64"; break;
        case 16 * 1024 * 1024: flash_chip_model = "is25lp128"; break;
        default: error_report("Error: only 2, 4, 8, 16 MB flash images are supported"); return;
    }

    DeviceState *flash_dev = qdev_new(flash_chip_model);
    qdev_prop_set_drive(flash_dev, "drive", blk);
    /* The SPI controller sends complete wire bytes during dummy phases. */
    qdev_prop_set_bit(flash_dev, "byte-dummy-cycles", true);
    qdev_prop_set_uint8(flash_dev, "cs", 0);
    qdev_realize_and_unref(flash_dev, spi_bus, &error_fatal);
    qdev_connect_gpio_out_named(spi_master, SSI_GPIO_CS, 0,
                                qdev_get_gpio_in_named(flash_dev, SSI_GPIO_CS, 0));
}

static void esp32_machine_init_psram(Esp32SocState *ss, uint32_t size_mbytes)
{
    /* PSRAM attached to SPI1, CS1 */
    DeviceState *spi_master = DEVICE(&ss->spi[1]);
    BusState* spi_bus = qdev_get_child_bus(spi_master, "spi");
    DeviceState *psram = qdev_new(TYPE_SSI_PSRAM);
    qdev_prop_set_uint32(psram, "size_mbytes", size_mbytes);
    qdev_prop_set_uint8(psram, "cs", 1);
    qdev_realize_and_unref(psram, spi_bus, &error_fatal);
    qdev_connect_gpio_out_named(spi_master, SSI_GPIO_CS, 1,
                                qdev_get_gpio_in_named(psram, SSI_GPIO_CS, 0));
}

static void esp32_machine_init_i2c(Esp32SocState *s)
{
    /* It should be possible to create an I2C device from the command line,
     * however for this to work the I2C bus must be reachable from sysbus-default.
     * At the moment the peripherals are added to an unrelated bus, to avoid being
     * reset on CPU reset.
     * If we find a way to decouple peripheral reset from sysbus reset,
     * we can move them to the sysbus and thus enable creation of i2c devices.
     */
    DeviceState *i2c_master = DEVICE(&s->i2c[0]);
    I2CBus* i2c_bus = I2C_BUS(qdev_get_child_bus(i2c_master, "i2c"));
    I2CSlave* tmp105 = i2c_slave_create_simple(i2c_bus, "tmp105", 0x48);
    object_property_set_int(OBJECT(tmp105), "temperature", 25 * 1000, &error_fatal);
}

static void esp32_machine_init_openeth(Esp32SocState *ss)
{
    SysBusDevice *sbd;
    MemoryRegion* sys_mem = get_system_memory();
    hwaddr reg_base = DR_REG_EMAC_BASE;
    hwaddr desc_base = reg_base + 0x400;
    qemu_irq irq = qdev_get_gpio_in(DEVICE(&ss->intmatrix), ETS_ETH_MAC_INTR_SOURCE);

    DeviceState* open_eth_dev = qemu_create_nic_device("open_eth", true, NULL);
    if (!open_eth_dev) {
        return;
    }

    ss->eth = open_eth_dev;
    sbd = SYS_BUS_DEVICE(open_eth_dev);
    sysbus_realize_and_unref(sbd, &error_fatal);
    sysbus_connect_irq(sbd, 0, irq);
    memory_region_add_subregion(sys_mem, reg_base, sysbus_mmio_get_region(sbd, 0));
    memory_region_add_subregion(sys_mem, desc_base, sysbus_mmio_get_region(sbd, 1));
}

static void esp32_machine_init_sd(Esp32MachineState *ms)
{
    Esp32SocState *ss = &ms->esp32;
    DriveInfo *dinfo = drive_get(IF_SD, 0, 0);
    if (dinfo) {
        DeviceState *card;

        if (ms->sdspi) {
            DeviceState *sd_adapter;
            SSIBus *spi_bus = ss->spi[3].spi;

            /*
             * The ESP32-2432S028 board pulls the SD MISO line high while
             * GPIO5 deasserts CS.  ESP-IDF uses this state to poll whether
             * the card is ready before issuing each command.
             */
            ssi_set_idle_value(spi_bus, 0xff);
            sd_adapter = ssi_create_peripheral(spi_bus, "ssi-sd");
            qdev_connect_gpio_out_named(
                DEVICE(&ss->gpio), "gpio-out", 5,
                qdev_get_gpio_in_named(sd_adapter, SSI_GPIO_CS, 0));

            card = qdev_new(TYPE_SD_CARD_SPI);
            qdev_prop_set_drive_err(card, "drive",
                                    blk_by_legacy_dinfo(dinfo),
                                    &error_fatal);
            qdev_realize_and_unref(
                card, qdev_get_child_bus(sd_adapter, "sd-bus"),
                &error_fatal);
            return;
        }

        card = qdev_new(TYPE_SD_CARD);
        qdev_prop_set_drive_err(card, "drive", blk_by_legacy_dinfo(dinfo),
                                &error_fatal);
        /* See the comment on not using sysbus-default in esp32_machine_init_i2c */
        DeviceState *sdmmc = DEVICE(&ss->sdmmc);
        SDBus* sd_bus = SD_BUS(qdev_get_child_bus(sdmmc, "sd-bus"));
        qdev_realize_and_unref(card, BUS(sd_bus), &error_fatal);
    }
}

static void esp32_machine_reset_button(void *opaque, int line, int level)
{
    Esp32MachineState *ms = opaque;
    Esp32SocState *ss = &ms->esp32;

    if (!level) {
        return;
    }

    ss->requested_reset = ESP32_SOC_RESET_ALL;
    for (int cpu = 0; cpu < ESP32_CPU_COUNT; cpu++) {
        ss->rtc_cntl.reset_cause[cpu] = ESP32_POWERON_RESET;
    }
    qemu_system_reset_request(SHUTDOWN_CAUSE_HOST_QMP_SYSTEM_RESET);
}

static void esp32_machine_boot_button(void *opaque, int line, int level)
{
    Esp32MachineState *ms = opaque;

    esp32_gpio_set_input(&ms->esp32.gpio, 0, !level);
    ms->esp32.gpio.strap_mode = level ? ESP32_STRAP_MODE_UART_BOOT :
                                        ESP32_STRAP_MODE_FLASH_BOOT;
}

static void esp32_machine_init_buttons(Esp32MachineState *ms, DeviceState *panel)
{
    I2CBus *bus = ms->esp32.i2c[0].bus;
    const char *type = ms->pcf8575_buttons ? TYPE_PCF8575 : TYPE_PCF8574;
    uint32_t addr = ms->pcf8575_buttons ? ms->pcf8575_addr : ms->pcf8574_addr;
    I2CSlave *pcf = i2c_slave_create_simple(bus, type, addr);
    DeviceState *buttons = qdev_new("esp32-buttons");

    /* Keep console 0 on the LCD. Give the second console its own QMP ID. */
    buttons->id = g_strdup_printf("%s-buttons", type);
    qdev_prop_set_bit(buttons, "pcf8575", ms->pcf8575_buttons);
    sysbus_realize_and_unref(SYS_BUS_DEVICE(buttons), &error_fatal);
    for (int i = 0; i < 8; i++) {
        qdev_connect_gpio_out(buttons, i, qdev_get_gpio_in(DEVICE(pcf), i));
    }
    qdev_connect_gpio_out_named(panel, "boot-hold", 0,
                                qdev_get_gpio_in_named(buttons, "hold", 0));
}

static void esp32_machine_init_cyd_panel(Esp32MachineState *ms)
{
    Esp32SocState *ss = &ms->esp32;
    bool external_buttons = ms->pcf8574_buttons || ms->pcf8575_buttons;
    DeviceState *panel;

    if (!ms->st7789 && !ms->ili9341) {
        return;
    }

    panel = qdev_new(ms->ili9341 ? "ili9341" : "st7789");
    qdev_prop_set_uint32(panel, "lcd-rotation", ms->lcd_rotation);
    if (ms->st7789_square) {
        qdev_prop_set_bit(panel, "square", true);
    }
    if (external_buttons) {
        qdev_prop_set_bit(panel, "external-buttons", true);
    } else {
        object_property_set_link(OBJECT(panel), "keyboard-uart",
                                 OBJECT(&ss->uart[0]), &error_fatal);
    }
    ssi_realize_and_unref(panel, ss->spi[2].spi, &error_fatal);

    if (external_buttons) {
        esp32_machine_init_buttons(ms, panel);
    }

    qdev_connect_gpio_out_named(
        DEVICE(&ss->gpio), "gpio-out", 15,
        qdev_get_gpio_in_named(panel, SSI_GPIO_CS, 0));
    qdev_connect_gpio_out_named(
        DEVICE(&ss->gpio), "gpio-out", 2,
        qdev_get_gpio_in_named(panel, "dc", 0));
    qdev_connect_gpio_out_named(
        DEVICE(&ss->gpio), "gpio-out", 21,
        qdev_get_gpio_in_named(panel, "backlight", 0));
    qdev_connect_gpio_out_named(
        panel, "reset-button", 0,
        qemu_allocate_irq(esp32_machine_reset_button, ms, 0));
    qdev_connect_gpio_out_named(
        panel, "boot-button", 0,
        qemu_allocate_irq(esp32_machine_boot_button, ms, 0));
}

static void esp32_machine_init(MachineState *machine)
{
    Esp32MachineState *ms = ESP32_MACHINE(machine);

    if (ms->flash_cache_timing) {
        if (!esp32_cycles_enabled || qemu_tcg_mttcg_enabled() ||
            machine->ram_size || !ms->flash_cache_refill_ns) {
            error_report("esp32-approx-v1 requires cycle-timing=on, "
                         "TCG thread=single, no PSRAM and an explicit "
                         "flash-cache-refill-ns in 1..1000000000");
            exit(1);
        }
    } else if (ms->flash_cache_refill_ns) {
        error_report("flash-cache-refill-ns requires "
                     "flash-cache-timing=esp32-approx-v1");
        exit(1);
    }
    if (esp32_cycles_realtime && !esp32_cycles_enabled) {
        error_report("cycle-realtime requires cycle-timing=on");
        exit(1);
    }
    if (esp32_cycles_enabled) {
        static Error *blocker;

        if (!tcg_enabled() || icount_enabled() ||
            replay_mode != REPLAY_MODE_NONE || machine->smp.cpus != 2) {
            error_report("cycle-timing requires -smp 2 and TCG "
                         "without icount or replay");
            exit(1);
        }
        error_setg(&blocker, "ESP32 cycle timing cannot be migrated");
        migrate_add_blocker(&blocker, &error_fatal);
        esp32_cycles_init(OBJECT(machine));
    }
    BlockBackend* blk = NULL;
    DriveInfo *dinfo = drive_get(IF_MTD, 0, 0);
    if (dinfo) {
        qemu_log("Adding SPI flash device\n");
        blk = blk_by_legacy_dinfo(dinfo);
    } else {
        qemu_log("Not initializing SPI Flash\n");
    }

    if (ms->flash_cache_timing && !blk) {
        error_report("esp32-approx-v1 requires a Flash MTD drive");
        exit(1);
    }
    object_initialize_child(OBJECT(ms), "soc", &ms->esp32, TYPE_ESP32_SOC);
    Esp32SocState *ss = ESP32_SOC(&ms->esp32);
    if (ms->flash_cache_timing) {
        esp32_dport_init_flash_timing(&ss->dport, ms->flash_cache_refill_ns);
        esp32_cycles_init_flash(OBJECT(machine), &ss->dport.flash_timing->model,
            ss->dport.flash_timing->generation, &ss->dport,
            esp32_dport_resolve_flash);
    }

    if (ms->pcf8574_buttons && ms->pcf8575_buttons) {
        error_report("pcf8574-buttons and pcf8575-buttons are mutually exclusive");
        exit(1);
    }
    if ((ms->pcf8574_buttons || ms->pcf8575_buttons) &&
        (ms->modular || (!ms->st7789 && !ms->ili9341))) {
        error_report("%s-buttons requires a CYD panel and modular=off",
                     ms->pcf8575_buttons ? TYPE_PCF8575 : TYPE_PCF8574);
        exit(1);
    }
    if (ms->lcd_rotation && !ms->st7789 && !ms->ili9341) {
        error_report("lcd-rotation requires st7789=on or ili9341=on");
        exit(1);
    }
    if (ms->ili9341 && (ms->st7789 || ms->modular)) {
        error_report("ili9341 requires st7789=off and modular=off");
        exit(1);
    }
    if (ms->st7789_square && (!ms->st7789 || ms->modular)) {
        error_report("st7789-square requires st7789=on and modular=off");
        exit(1);
    }

    qdev_prop_set_bit(DEVICE(&ss->spi[3]), "wire-timing", ms->sdspi_timing);

    if (blk) {
        ss->dport.flash_blk = blk;
    }
    qdev_prop_set_chr(DEVICE(ss), "serial0", serial_hd(0));
    qdev_prop_set_chr(DEVICE(ss), "serial1", serial_hd(1));
    qdev_prop_set_chr(DEVICE(ss), "serial2", serial_hd(2));
    if (machine->ram_size > 0) {
        qdev_prop_set_bit(DEVICE(&ss->dport), "has_psram", true);
    }
    qdev_prop_set_bit(DEVICE(ss), "rgb-enabled",
                      !ms->st7789 && !ms->ili9341 && !ms->modular);
    if (ms->modular) {
        qdev_prop_set_bit(DEVICE(&ss->gpio),"matrix-enabled",true);
        qdev_prop_set_bit(DEVICE(&ss->gpio),"matrix-c3",false);
    }
    qdev_prop_set_uint32(DEVICE(&ss->i2s0), "volume", ms->dac_volume);
    qdev_prop_set_uint32(DEVICE(&ss->i2s0), "sample-rate", ms->dac_rate);
    if (machine->audiodev) {
        qdev_prop_set_string(
            DEVICE(&ss->i2s0), "audiodev", machine->audiodev);
    }

    qdev_realize(DEVICE(ss), NULL, &error_fatal);

    if (blk) {
        esp32_machine_init_spi_flash(ss, blk);
    }

    if (machine->ram_size > 0) {
        esp32_machine_init_psram(ss, (uint32_t) (machine->ram_size / MiB));
    }

    if (ms->modular) {
        memory_region_add_subregion_overlap(get_system_memory(),0x3ff49000,
            sysbus_mmio_get_region(SYS_BUS_DEVICE(&ss->gpio),1),0);
        for (unsigned host=2;host<=3;host++) {
            unsigned base = host==2 ? 11 : 68;
            for (unsigned cs=0;cs<3;cs++) qdev_connect_gpio_out_named(DEVICE(&ss->spi[host]),SSI_GPIO_CS,cs,
                qdev_get_gpio_in_named(DEVICE(&ss->gpio),"func-in",base+cs));
        }
    } else {
        esp32_machine_init_i2c(ss);
    }

    esp32_machine_init_openeth(ss);

    esp32_machine_init_sd(ms);

    esp32_machine_init_cyd_panel(ms);

    /* Need MMU initialized prior to ELF loading,
     * so that ELF gets loaded into virtual addresses
     */
    cpu_reset(CPU(&ss->cpu[0]));

    const char *load_elf_filename = NULL;
    if (machine->firmware) {
        load_elf_filename = machine->firmware;
    }
    if (machine->kernel_filename) {
        qemu_log("Warning: both -bios and -kernel arguments specified. Only loading the the -kernel file.\n");
        load_elf_filename = machine->kernel_filename;
    }

    if (load_elf_filename) {
        uint64_t elf_entry;
        uint64_t elf_lowaddr;
        int size = load_elf(load_elf_filename, NULL,
                               translate_phys_addr, &ss->cpu[0],
                               &elf_entry, &elf_lowaddr,
                               NULL, NULL, 0, EM_XTENSA, 0, 0);
        if (size < 0) {
            error_report("Error: could not load ELF file '%s'", load_elf_filename);
            exit(1);
        }

        if (elf_entry != XCHAL_RESET_VECTOR_PADDR) {
            // Since ROM is empty when loading elf file AND
            // PC value is 0x40000400 after reset
            // need to jump to elf entry point to run a programm
            uint8_t p[4];
            memcpy(p, &elf_entry, 4);
            uint8_t boot[] = {
                0x06, 0x01, 0x00,       /* j    1 */
                0x00,                   /* .literal_position */
                p[0], p[1], p[2], p[3], /* .literal elf_entry */
                                        /* 1: */
                0x01, 0xff, 0xff,       /* l32r a0, elf_entry */
                0xa0, 0x00, 0x00,       /* jx   a0 */
            };
            // Write boot function to reset-vector address (0x40000400) of the CPU 0
            rom_add_blob_fixed_as("boot", boot, sizeof(boot), XCHAL_RESET_VECTOR_PADDR, CPU(&ss->cpu[0])->as);
            ss->cpu[0].env.pc = XCHAL_RESET_VECTOR_PADDR;
        }
    } else {
        char *rom_binary = qemu_find_file(QEMU_FILE_TYPE_BIOS, "esp32-v3-rom.bin");
        if (rom_binary == NULL) {
            error_report("Error: -bios argument not set, and ROM code binary not found (1)");
            exit(1);
        }

        int size = load_image_targphys_as(rom_binary, esp32_memmap[ESP32_MEMREGION_IROM].base, esp32_memmap[ESP32_MEMREGION_IROM].size, CPU(&ss->cpu[0])->as);
        if (size < 0) {
            error_report("Error: could not load ROM binary '%s'", rom_binary);
            exit(1);
        }
        g_free(rom_binary);

        rom_binary = qemu_find_file(QEMU_FILE_TYPE_BIOS, "esp32-v3-rom-app.bin");
        if (rom_binary == NULL) {
            error_report("Error: -bios argument not set, and ROM code binary not found (2)");
            exit(1);
        }

        size = load_image_targphys_as(rom_binary, esp32_memmap[ESP32_MEMREGION_IROM].base, esp32_memmap[ESP32_MEMREGION_IROM].size, CPU(&ss->cpu[1])->as);
        if (size < 0) {
            error_report("Error: could not load ROM binary '%s'", rom_binary);
            exit(1);
        }
        g_free(rom_binary);
    }
}

static ram_addr_t esp32_fixup_ram_size(ram_addr_t requested_size)
{
    ram_addr_t size;
    if (requested_size == 0) {
        size = 0;
    } else if (requested_size <= 2 * MiB) {
        size = 2 * MiB;
    } else if (requested_size <= 4 * MiB ) {
        size = 4 * MiB;
    } else {
        qemu_log("RAM size larger than 4 MB not supported\n");
        size = 4 * MiB;
    }
    return size;
}

static bool esp32_machine_get_sdspi(Object *obj, Error **errp)
{
    return ESP32_MACHINE(obj)->sdspi;
}

static void esp32_machine_set_sdspi(Object *obj, bool value, Error **errp)
{
    ESP32_MACHINE(obj)->sdspi = value;
}

static bool esp32_machine_get_sdspi_timing(Object *obj, Error **errp)
{
    return ESP32_MACHINE(obj)->sdspi_timing;
}

static void esp32_machine_set_sdspi_timing(Object *obj, bool value, Error **errp)
{
    ESP32_MACHINE(obj)->sdspi_timing = value;
}

static bool esp32_modular_get(Object *obj, Error **errp)
{ return ESP32_MACHINE(obj)->modular; }
static void esp32_modular_set(Object *obj, bool value, Error **errp)
{ ESP32_MACHINE(obj)->modular=value; }

static bool esp32_machine_get_ili9341(Object *obj, Error **errp)
{
    return ESP32_MACHINE(obj)->ili9341;
}

static void esp32_machine_set_ili9341(Object *obj, bool value, Error **errp)
{
    ESP32_MACHINE(obj)->ili9341 = value;
}

static bool esp32_machine_get_square(Object *obj, Error **errp)
{
    return ESP32_MACHINE(obj)->st7789_square;
}

static void esp32_machine_set_square(Object *obj, bool value, Error **errp)
{
    ESP32_MACHINE(obj)->st7789_square = value;
}

static bool esp32_machine_get_st7789(Object *obj, Error **errp)
{
    return ESP32_MACHINE(obj)->st7789;
}

static void esp32_machine_set_st7789(Object *obj, bool value, Error **errp)
{
    ESP32_MACHINE(obj)->st7789 = value;
}

static bool esp32_machine_get_buttons(Object *obj, Error **errp)
{
    return ESP32_MACHINE(obj)->pcf8574_buttons;
}

static void esp32_machine_set_buttons(Object *obj, bool value, Error **errp)
{
    ESP32_MACHINE(obj)->pcf8574_buttons = value;
}

static bool esp32_machine_get_pcf8575_buttons(Object *obj, Error **errp)
{
    return ESP32_MACHINE(obj)->pcf8575_buttons;
}

static void esp32_machine_set_pcf8575_buttons(Object *obj, bool value,
                                             Error **errp)
{
    ESP32_MACHINE(obj)->pcf8575_buttons = value;
}

static void esp32_machine_get_pcf_addr(Object *obj, Visitor *v,
                                       const char *name, void *opaque,
                                       Error **errp)
{
    Esp32MachineState *ms = ESP32_MACHINE(obj);
    uint32_t addr = !strcmp(name, "pcf8575-addr") ? ms->pcf8575_addr :
                                                   ms->pcf8574_addr;

    visit_type_uint32(v, name, &addr, errp);
}

static void esp32_machine_set_pcf_addr(Object *obj, Visitor *v,
                                       const char *name, void *opaque,
                                       Error **errp)
{
    uint32_t addr;

    if (!visit_type_uint32(v, name, &addr, errp)) {
        return;
    }
    if (!strcmp(name, "pcf8575-addr")) {
        if (addr < 0x20 || addr > 0x27) {
            error_setg(errp, "pcf8575-addr must be 0x20..0x27");
            return;
        }
        ESP32_MACHINE(obj)->pcf8575_addr = addr;
        return;
    }
    if (!((addr >= 0x20 && addr <= 0x27) ||
          (addr >= 0x38 && addr <= 0x3f))) {
        error_setg(errp, "pcf8574-addr must be 0x20..0x27 or 0x38..0x3f");
        return;
    }
    ESP32_MACHINE(obj)->pcf8574_addr = addr;
}

static void esp32_machine_get_lcd_rotation(
    Object *obj, Visitor *visitor, const char *name,
    void *opaque, Error **errp)
{
    uint32_t value = ESP32_MACHINE(obj)->lcd_rotation;

    visit_type_uint32(visitor, name, &value, errp);
}

static void esp32_machine_set_lcd_rotation(
    Object *obj, Visitor *visitor, const char *name,
    void *opaque, Error **errp)
{
    uint32_t value = 0;

    if (visit_type_uint32(visitor, name, &value, errp)) {
        ESP32_MACHINE(obj)->lcd_rotation = value;
    }
}

static void esp32_machine_get_dac_volume(
    Object *obj, Visitor *visitor, const char *name,
    void *opaque, Error **errp)
{
    uint32_t value = ESP32_MACHINE(obj)->dac_volume;
    visit_type_uint32(visitor, name, &value, errp);
}

static void esp32_machine_set_dac_volume(
    Object *obj, Visitor *visitor, const char *name,
    void *opaque, Error **errp)
{
    uint32_t value = 0;
    if (!visit_type_uint32(visitor, name, &value, errp)) {
        return;
    }
    if (value > 100) {
        error_setg(errp, "dac-volume must be in the range 0..100");
        return;
    }
    ESP32_MACHINE(obj)->dac_volume = value;
}

static void esp32_machine_get_dac_rate(
    Object *obj, Visitor *visitor, const char *name,
    void *opaque, Error **errp)
{
    uint32_t value = ESP32_MACHINE(obj)->dac_rate;
    visit_type_uint32(visitor, name, &value, errp);
}

static void esp32_machine_set_dac_rate(
    Object *obj, Visitor *visitor, const char *name,
    void *opaque, Error **errp)
{
    uint32_t value = 0;
    if (!visit_type_uint32(visitor, name, &value, errp)) {
        return;
    }
    if (!value || value > 96000) {
        error_setg(errp, "dac-rate must be in the range 1..96000");
        return;
    }
    ESP32_MACHINE(obj)->dac_rate = value;
}

static void esp32_machine_instance_init(Object *obj)
{
    Esp32MachineState *ms = ESP32_MACHINE(obj);

    ms->dac_volume = 70;
    ms->dac_rate = 8000;
    ms->pcf8574_addr = 0x20;
    ms->pcf8575_addr = 0x20;
}

static bool esp32_machine_get_cycles(Object *obj, Error **errp)
{
    return esp32_cycles_enabled;
}

static void esp32_machine_set_cycles(Object *obj, bool value, Error **errp)
{
    if (current_machine && current_machine->accelerator) {
        error_setg(errp, "cycle-timing must be set at machine creation");
        return;
    }
    esp32_cycles_enabled = value;
}

static bool esp32_machine_get_realtime(Object *obj, Error **errp)
{
    return esp32_cycles_realtime;
}

static void esp32_machine_set_realtime(Object *obj, bool value, Error **errp)
{
    if (current_machine && current_machine->accelerator) {
        error_setg(errp, "cycle-realtime must be set at machine creation");
        return;
    }
    esp32_cycles_realtime = value;
}

static char *esp32_machine_get_flash_timing(Object *obj, Error **errp)
{
    return g_strdup(ESP32_MACHINE(obj)->flash_cache_timing ?
                    "esp32-approx-v1" : "off");
}

static void esp32_machine_set_flash_timing(Object *obj, const char *value,
                                          Error **errp)
{
    if (current_machine && current_machine->accelerator) {
        error_setg(errp, "flash-cache-timing must be set at machine creation");
        return;
    }
    if (strcmp(value, "off") && strcmp(value, "esp32-approx-v1")) {
        error_setg(errp, "flash-cache-timing must be off or esp32-approx-v1");
        return;
    }
    ESP32_MACHINE(obj)->flash_cache_timing = !strcmp(value, "esp32-approx-v1");
}

static void esp32_machine_get_flash_refill(Object *obj, Visitor *visitor,
    const char *name, void *opaque, Error **errp)
{
    uint64_t value = ESP32_MACHINE(obj)->flash_cache_refill_ns;

    visit_type_uint64(visitor, name, &value, errp);
}

static void esp32_machine_set_flash_refill(Object *obj, Visitor *visitor,
    const char *name, void *opaque, Error **errp)
{
    uint64_t value;

    if (current_machine && current_machine->accelerator) {
        error_setg(errp, "flash-cache-refill-ns must be set at machine creation");
        return;
    }
    if (!visit_type_uint64(visitor, name, &value, errp)) {
        return;
    }
    if (!value || value > ESP32_FLASH_CACHE_MAX_SERVICE_NS) {
        error_setg(errp, "flash-cache-refill-ns must be in 1..1000000000");
        return;
    }
    ESP32_MACHINE(obj)->flash_cache_refill_ns = value;
}

static void esp32_machine_instance_finalize(Object *obj)
{
    esp32_cycles_free_flash(obj);
}

/* Initialize machine type */
static void esp32_machine_class_init(ObjectClass *oc, void *data)
{
    MachineClass *mc = MACHINE_CLASS(oc);
    mc->desc = "Espressif ESP32 machine";
    mc->init = esp32_machine_init;
    mc->max_cpus = 2;
    mc->default_cpus = 2;
    mc->default_ram_size = 0;
    mc->fixup_ram_size = esp32_fixup_ram_size;
    object_class_property_add_str(oc, "flash-cache-timing",
                                  esp32_machine_get_flash_timing,
                                  esp32_machine_set_flash_timing);
    object_class_property_set_description(oc, "flash-cache-timing",
        "off (default) or esp32-approx-v1; uncalibrated external Flash cache");
    object_class_property_add(oc, "flash-cache-refill-ns", "uint64",
        esp32_machine_get_flash_refill, esp32_machine_set_flash_refill,
        NULL, NULL);
    object_class_property_set_description(oc, "flash-cache-refill-ns",
        "Explicit approximate 32-byte refill service, 1..1000000000 virtual ns");
    object_class_property_add_bool(oc, "cycle-timing",
                                   esp32_machine_get_cycles,
                                   esp32_machine_set_cycles);
    object_class_property_set_description(
        oc, "cycle-timing", "Use estimated LX6 cycles for virtual time");
    object_class_property_add_bool(oc, "cycle-realtime",
                                   esp32_machine_get_realtime,
                                   esp32_machine_set_realtime);
    object_class_property_set_description(
        oc, "cycle-realtime", "Limit estimated cycle execution to 1x");
    object_class_property_add_bool(oc, "sdspi",
                                   esp32_machine_get_sdspi,
                                   esp32_machine_set_sdspi);
    object_class_property_set_description(
        oc, "sdspi", "Attach the SD drive to ESP32 SPI3 with CS on GPIO5");
    object_class_property_add_bool(oc, "sdspi-timing",
                                   esp32_machine_get_sdspi_timing,
                                   esp32_machine_set_sdspi_timing);
    object_class_property_set_description(
        oc, "sdspi-timing", "Time SPI3 USER transfers using SPI_CLOCK (80 MHz APB)");
    object_class_property_add_bool(oc,"modular",esp32_modular_get,esp32_modular_set);
    object_class_property_add_bool(oc, "ili9341",
                                   esp32_machine_get_ili9341,
                                   esp32_machine_set_ili9341);
    object_class_property_set_description(
        oc, "ili9341", "Attach a landscape ILI9341 to CYD SPI2");
    object_class_property_add_bool(oc, "pcf8574-buttons",
                                   esp32_machine_get_buttons,
                                   esp32_machine_set_buttons);
    object_class_property_set_description(
        oc, "pcf8574-buttons", "Route CYD keyboard and button window to I2C0");
    object_class_property_add(
        oc, "pcf8574-addr", "uint32_t",
        esp32_machine_get_pcf_addr, esp32_machine_set_pcf_addr, NULL, NULL);
    object_class_property_set_description(
        oc, "pcf8574-addr", "7-bit PCF8574 or PCF8574A address (default 0x20)");
    object_class_property_add_bool(oc, "pcf8575-buttons",
                                   esp32_machine_get_pcf8575_buttons,
                                   esp32_machine_set_pcf8575_buttons);
    object_class_property_set_description(
        oc, "pcf8575-buttons", "Route CYD buttons to port 0 of a PCF8575 on I2C0");
    object_class_property_add(
        oc, "pcf8575-addr", "uint32_t",
        esp32_machine_get_pcf_addr, esp32_machine_set_pcf_addr, NULL, NULL);
    object_class_property_set_description(
        oc, "pcf8575-addr", "7-bit PCF8575 address 0x20..0x27 (default 0x20)");
    object_class_property_add_bool(oc, "st7789-square",
                                   esp32_machine_get_square,
                                   esp32_machine_set_square);
    object_class_property_set_description(
        oc, "st7789-square", "Use a 240x240 CYD viewport with st7789=on");
    object_class_property_add_bool(oc, "st7789",
                                   esp32_machine_get_st7789,
                                   esp32_machine_set_st7789);
    object_class_property_set_description(
        oc, "st7789",
        "Attach an ST7789 LCD to ESP32 SPI2 (CS15, DC2, backlight21)");
    object_class_property_add(
        oc, "lcd-rotation", "uint32_t",
        esp32_machine_get_lcd_rotation, esp32_machine_set_lcd_rotation,
        NULL, NULL);
    object_class_property_set_description(
        oc, "lcd-rotation", "Clockwise CYD LCD rotation in degrees (0/90/180/270)");
    object_class_property_add(
        oc, "dac-volume", "uint32_t",
        esp32_machine_get_dac_volume, esp32_machine_set_dac_volume,
        NULL, NULL);
    object_class_property_set_description(
        oc, "dac-volume", "ESP32 GPIO26 DAC output volume (0..100)");
    object_class_property_add(
        oc, "dac-rate", "uint32_t",
        esp32_machine_get_dac_rate, esp32_machine_set_dac_rate,
        NULL, NULL);
    object_class_property_set_description(
        oc, "dac-rate", "ESP32 GPIO26 DAC output sample rate");
    machine_add_audiodev_property(mc);
}

static const TypeInfo esp32_info = {
    .name = TYPE_ESP32_MACHINE,
    .parent = TYPE_MACHINE,
    .instance_size = sizeof(Esp32MachineState),
    .instance_init = esp32_machine_instance_init,
    .instance_finalize = esp32_machine_instance_finalize,
    .class_init = esp32_machine_class_init,
};

static void esp32_machine_type_init(void)
{
    type_register_static(&esp32_info);
}

type_init(esp32_machine_type_init);
