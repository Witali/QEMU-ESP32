/*
 * Experimental ESP8266 SoC and direct-ELF bring-up machine.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "elf.h"
#include "block/block.h"
#include "hw/block/flash.h"
#include "exec/address-spaces.h"
#include "hw/loader.h"
#include "hw/qdev-clock.h"
#include "hw/qdev-properties.h"
#include "hw/xtensa/esp8266.h"
#include "qapi/error.h"
#include "qemu/bitops.h"
#include "qemu/error-report.h"
#include "qemu/module.h"
#include "sysemu/qtest.h"
#include "sysemu/blockdev.h"
#include "sysemu/block-backend.h"
#include "sysemu/reset.h"
#include "sysemu/sysemu.h"
#include "sysemu/watchdog.h"

#define TYPE_ESP8266_MACHINE MACHINE_TYPE_NAME("esp8266")
OBJECT_DECLARE_SIMPLE_TYPE(Esp8266MachineState, ESP8266_MACHINE)

struct Esp8266MachineState {
    MachineState parent_obj;
    Esp8266SocState soc;
    bool rom_zero_clear;
    bool flash_writable;
    bool rtc_power_approx;
};

static void esp8266_watchdog_reset(void *opaque, int n, int level)
{
    Esp8266SocState *s = opaque;

    if (level) {
        if (get_watchdog_action() == WATCHDOG_ACTION_RESET) {
            esp8266_rtc_watchdog_reset(&s->rtc);
        }
        watchdog_perform_action();
    }
}

static void esp8266_machine_reset(void *opaque)
{
    Esp8266SocState *s = opaque;

    /* These children are not on an independently resetting peripheral bus. */
    device_cold_reset(DEVICE(&s->dport));
    device_cold_reset(DEVICE(&s->wdev_timer));
    device_cold_reset(DEVICE(&s->rng));
    device_cold_reset(DEVICE(&s->uart_irq));
    device_cold_reset(DEVICE(&s->cache));
    device_cold_reset(DEVICE(&s->iomux));
    device_cold_reset(DEVICE(&s->gpio));
    device_cold_reset(DEVICE(&s->sar));
    device_cold_reset(DEVICE(&s->phy_config));
    device_cold_reset(DEVICE(&s->wdt));
    /* RTC status/store/RAM remains powered across this digital reset. */
    device_cold_reset(DEVICE(&s->spi_irq));
    for (int i = 0; i < ARRAY_SIZE(s->spi); i++) {
        device_cold_reset(DEVICE(&s->spi[i]));
    }
    for (int i = 0; i < ARRAY_SIZE(s->uart); i++) {
        device_cold_reset(DEVICE(&s->uart[i]));
    }
    xtensa_select_static_vectors(&s->cpu.env, 1);
    cpu_reset(CPU(&s->cpu));
    /* Re-drive the retained RTC IRQ after resetting the digital CPU domain. */
    device_cold_reset(DEVICE(&s->rtc));
    if (s->direct_boot) {
        s->cpu.env.pc = s->entry;
    }
}

static void esp8266_soc_init(Object *obj)
{
    Esp8266SocState *s = ESP8266_SOC(obj);

    qbus_init(&s->periph_bus, sizeof(s->periph_bus), TYPE_SYSTEM_BUS,
              DEVICE(s), "esp8266-peripherals");
    object_initialize_child(obj, "cpu0", &s->cpu,
                            XTENSA_CPU_TYPE_NAME("lx106"));
    object_initialize_child(obj, "dport", &s->dport, TYPE_ESP8266_DPORT);
    s->cpu_clk = qdev_get_clock_out(DEVICE(&s->dport), "cpu-clock");
    qdev_connect_clock_in(DEVICE(&s->cpu), "clk-in", s->cpu_clk);
    object_initialize_child(obj, "uart-irq", &s->uart_irq, TYPE_OR_IRQ);
    object_initialize_child(obj, "cache", &s->cache, TYPE_ESP8266_CACHE);
    object_initialize_child(obj, "iomux", &s->iomux, TYPE_ESP8266_IOMUX);
    object_initialize_child(obj, "gpio", &s->gpio, TYPE_ESP8266_GPIO);
    object_initialize_child(obj, "rtc", &s->rtc, TYPE_ESP8266_RTC);
    object_initialize_child(obj, "wdt", &s->wdt, TYPE_ESP8266_WDT);
    object_initialize_child(obj, "wdev-timer", &s->wdev_timer,
                            TYPE_ESP8266_WDEV_TIMER);
    object_initialize_child(obj, "rng", &s->rng, TYPE_ESP32_RNG);
    qdev_init_gpio_in_named(DEVICE(obj), esp8266_watchdog_reset,
                            "watchdog-reset", 1);
    object_initialize_child(obj, "sar", &s->sar, TYPE_ESP8266_SAR);
    object_initialize_child(obj, "efuse", &s->efuse, TYPE_ESP8266_EFUSE);
    object_initialize_child(obj, "phy-config", &s->phy_config,
                            TYPE_ESP8266_PHY_CONFIG);
    object_initialize_child(obj, "spi-irq", &s->spi_irq, TYPE_OR_IRQ);
    for (int i = 0; i < ARRAY_SIZE(s->spi); i++) {
        g_autofree char *name = g_strdup_printf("spi%d", i);

        object_initialize_child(obj, name, &s->spi[i], TYPE_ESP8266_SPI);
    }
    /* Model a board wired for flash boot, independently of ROM contents. */
    qdev_prop_set_uint32(DEVICE(&s->gpio), "initial-inputs",
                         (1U << 0) | (1U << 2));
    qdev_prop_set_uint32(DEVICE(&s->gpio), "initial-input-mask",
                         (1U << 0) | (1U << 2) | (1U << 15));
    for (int i = 0; i < ARRAY_SIZE(s->uart); i++) {
        g_autofree char *name = g_strdup_printf("uart%d", i);

        object_initialize_child(obj, name, &s->uart[i], TYPE_ESP8266_UART);
    }
}

static void esp8266_soc_realize(DeviceState *dev, Error **errp)
{
    Esp8266SocState *s = ESP8266_SOC(dev);
    MemoryRegion *memory = get_system_memory();

    qdev_realize(DEVICE(&s->cpu), NULL, &error_fatal);
    qdev_realize(DEVICE(&s->dport), &s->periph_bus, &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->dport), 0, ESP8266_DPORT_IRQ_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->dport), 1, ESP8266_DPORT_CLOCK_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->dport), 2, ESP8266_WDEV_ENABLE_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->dport), 3,
                    ESP8266_DPORT_PERIPHERAL_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->dport), 4, ESP8266_DPORT_PIN_SWAP_BASE);
    /* LX106 external inputs 12/6/7 map to NMI14/WDT8/FRC1 IRQ9. */
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->dport), 0,
                       xtensa_get_extints(&s->cpu.env)[12]);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->dport), 1,
                       xtensa_get_extints(&s->cpu.env)[6]);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->dport), 2,
                       xtensa_get_extints(&s->cpu.env)[7]);
    qdev_realize(DEVICE(&s->wdev_timer), &s->periph_bus, &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->wdev_timer), 0, ESP8266_WDEV_COUNT);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->wdev_timer), 1, ESP8266_WDEV_EVENT);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->wdev_timer), 2, ESP8266_WDEV_TX_STATUS);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->wdev_timer), 3, ESP8266_WDEV_TSF_BASE);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->wdev_timer), 0,
        qdev_get_gpio_in_named(DEVICE(&s->dport), "wdev", 27));
    /*
     * SDK WDEV_RAND has the same 32-bit random-word contract as this device.
     * Reuse a separate instance, not ESP32 Wi-Fi registers or reset domains.
     * OUR APPROXIMATION: QEMU guest entropy, without analog/RF timing or
     * entropy-source health/status modeling. QEMU's -seed/replay modes apply.
     */
    qdev_realize(DEVICE(&s->rng), &s->periph_bus, &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rng), 0, ESP8266_WDEV_RANDOM_BASE);
    memory_region_init_ram(&s->dram, OBJECT(s), "esp8266.dram",
                           ESP8266_DRAM_SIZE, &error_fatal);
    memory_region_add_subregion(memory, ESP8266_DRAM_BASE, &s->dram);
    memory_region_init_ram(&s->iram, OBJECT(s), "esp8266.iram",
                           ESP8266_IRAM_SIZE, &error_fatal);
    memory_region_add_subregion(memory, ESP8266_IRAM_BASE, &s->iram);
    /* Empty unless the supplied synthetic ELF includes its own vectors. */
    memory_region_init_rom(&s->rom, OBJECT(s), "esp8266.rom",
                           ESP8266_ROM_SIZE, &error_fatal);
    memory_region_add_subregion(memory, ESP8266_ROM_BASE, &s->rom);

    qdev_realize(DEVICE(&s->rtc), &s->periph_bus, &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 0, ESP8266_RTC_STATE_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 1, ESP8266_RTC_STORE_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 2, ESP8266_RTC_CONTROL_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 3, ESP8266_RTC_RAM_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 4, ESP8266_RTC_INT_ENABLE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 5, ESP8266_RTC_ALARM);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 6, ESP8266_RTC_COUNTER);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 7, ESP8266_RTC_GPIO_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 8, ESP8266_RTC_POWER_PROFILE_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 9, ESP8266_RTC_POWER_CONTROL_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 10, ESP8266_RTC_CLOCK_CONFIG_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 11, ESP8266_RTC_WAKE_PAD_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 12,
                    ESP8266_RTC_ANALOG_CONFIG_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->rtc), 13, ESP8266_RTC_PAD_TAIL_BASE);
    /* External input3 is the ROM's ETS_RTC_INUM3, level-triggered on LX106. */
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->rtc), 0,
                       xtensa_get_extints(&s->cpu.env)[3]);

    qdev_realize(DEVICE(&s->wdt), &s->periph_bus, &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->wdt), 0, ESP8266_WDT_BASE);
    qdev_connect_gpio_out_named(DEVICE(&s->dport), "wdt-clock-gated", 0,
        qdev_get_gpio_in_named(DEVICE(&s->wdt), "clock-gated", 0));
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->wdt), 0,
                       qdev_get_gpio_in_named(DEVICE(&s->dport), "edge", 0));
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->wdt), 1,
                       qdev_get_gpio_in_named(dev, "watchdog-reset", 0));

    qdev_realize(DEVICE(&s->sar), &s->periph_bus, &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->sar), 0, ESP8266_SAR_ROM_CLEAR);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->sar), 1, ESP8266_SAR_I2C_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->sar), 2, ESP8266_SAR_CLOCK);

    qdev_realize(DEVICE(&s->efuse), &s->periph_bus, &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->efuse), 0, ESP8266_EFUSE_BASE);

    qdev_realize(DEVICE(&s->phy_config), &s->periph_bus, &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->phy_config), 0, ESP8266_PHY_CONFIG_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->phy_config), 1,
                    ESP8266_PHY_SDK_BB_SAMPLE_BASE);
    {
        static const hwaddr ant_bases[ESP8266_PHY_ANT_WORDS] = {
            ESP8266_PHY_ANT_SET_BASE, ESP8266_PHY_ANT_FIELD_BASE,
            ESP8266_PHY_ANT_SELECT_BASE,
        };

        for (unsigned i = 0; i < ARRAY_SIZE(ant_bases); i++) {
            sysbus_mmio_map(SYS_BUS_DEVICE(&s->phy_config), 2 + i,
                            ant_bases[i]);
        }
    }

    sysbus_mmio_map(SYS_BUS_DEVICE(&s->phy_config),
                    ESP8266_PHY_RF_INIT_WORD_MMIO,
                    ESP8266_PHY_SDK_RF_INIT_WORD_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->phy_config),
                    ESP8266_PHY_PBUS_WORD_MMIO,
                    ESP8266_PHY_SDK_PBUS_WORD_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->phy_config),
                    ESP8266_PHY_RF_INIT_FIELD_MMIO,
                    ESP8266_PHY_SDK_RF_INIT_FIELD_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->phy_config),
                    ESP8266_PHY_MAC_CONTROL_MMIO,
                    ESP8266_PHY_MAC_CONTROL_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->phy_config),
                    ESP8266_PHY_PBUS_CONTROL_MMIO,
                    ESP8266_PHY_PBUS_CONTROL_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->phy_config),
                    ESP8266_PHY_PBUS_DATA_MMIO,
                    ESP8266_PHY_PBUS_DATA_BASE);
    {
        static const hwaddr rx_bases[ESP8266_PHY_DIG_RX_WORDS] = {
            ESP8266_PHY_DIG_RX_CONTROL_BASE, ESP8266_PHY_DIG_RX_TOGGLE_BASE,
        };

        for (unsigned i = 0; i < ARRAY_SIZE(rx_bases); i++) {
            sysbus_mmio_map(SYS_BUS_DEVICE(&s->phy_config),
                            ESP8266_PHY_DIG_RX_MMIO + i, rx_bases[i]);
        }
    }

    sysbus_mmio_map(SYS_BUS_DEVICE(&s->phy_config),
                    ESP8266_PHY_RF_CHANNEL_CONTROL_MMIO,
                    ESP8266_PHY_RF_CHANNEL_CONTROL_BASE);

    qdev_realize(DEVICE(&s->cache), &s->periph_bus, &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->cache), 0, ESP8266_CACHE_CTRL_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->cache), 1, ESP8266_CACHE_BASE);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->cache), 2, ESP8266_CACHE_ALLOC_BASE);
    for (int i = 0; i < 2; i++) {
        sysbus_mmio_map(SYS_BUS_DEVICE(&s->cache), 3 + i,
                        ESP8266_CACHE_IRAM_BASE + i * ESP8266_CACHE_BANK_SIZE);
    }

    qdev_prop_set_uint16(DEVICE(&s->spi_irq), "num-lines", 2);
    qdev_realize(DEVICE(&s->spi_irq), NULL, &error_fatal);
    qdev_connect_gpio_out(DEVICE(&s->spi_irq), 0,
                          xtensa_get_extints(&s->cpu.env)[2]);
    if (s->cache.blk) {
        qdev_prop_set_uint8(DEVICE(&s->spi[0]), "connected-cs", 1);
        s->spi[0].array_writable = s->cache.flash_writable;
    }
    for (int i = 0; i < ARRAY_SIZE(s->spi); i++) {
        qdev_realize(DEVICE(&s->spi[i]), &s->periph_bus, &error_fatal);
        sysbus_mmio_map(SYS_BUS_DEVICE(&s->spi[i]), 0,
                        i ? ESP8266_SPI1_BASE : ESP8266_SPI0_BASE);
        sysbus_connect_irq(SYS_BUS_DEVICE(&s->spi[i]), 0,
                           qdev_get_gpio_in(DEVICE(&s->spi_irq), i));
    }
    if (s->cache.blk) {
        static const char *const parts[] = {
            "w25q80", "w25q16", "w25q32", "w25q64",
        };

        s->flash = qdev_new(parts[ctz32(s->cache.image_size) - 20]);
        object_property_add_child(OBJECT(s), "flash", OBJECT(s->flash));
        qdev_prop_set_bit(s->flash, "byte-dummy-cycles", true);
        /* Both backends share one node; only the NOR backend writes arrays. */
        object_property_set_str(OBJECT(s->flash), "drive",
            bdrv_get_node_name(blk_bs(s->cache.blk)), &error_fatal);
        ssi_realize_and_unref(s->flash, s->spi[0].bus, &error_fatal);
        s->cache.flash_blk = m25p80_get_blk(s->flash);
        qdev_connect_gpio_out_named(DEVICE(&s->spi[0]), SSI_GPIO_CS, 0,
            qdev_get_gpio_in_named(s->flash, SSI_GPIO_CS, 0));
    }
    qdev_realize(DEVICE(&s->iomux), &s->periph_bus, &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->iomux), 0, ESP8266_IOMUX_BASE);
    /* Link paths are valid after the SoC is attached to the machine. */
    object_property_set_link(OBJECT(&s->gpio), "iomux", OBJECT(&s->iomux),
                              &error_abort);
    qdev_realize(DEVICE(&s->gpio), &s->periph_bus, &error_fatal);
    sysbus_mmio_map(SYS_BUS_DEVICE(&s->gpio), 0, ESP8266_GPIO_BASE);
    sysbus_connect_irq(SYS_BUS_DEVICE(&s->gpio), 0,
                       xtensa_get_extints(&s->cpu.env)[4]);
    qdev_connect_gpio_out_named(DEVICE(&s->gpio), "wake", 0,
        qdev_get_gpio_in_named(DEVICE(&s->rtc), "gpio-wakeup", 0));
    for (int gpio = 0; gpio < 16; gpio++) {
        qdev_connect_gpio_out_named(DEVICE(&s->iomux), "config-changed", gpio,
            qdev_get_gpio_in_named(DEVICE(&s->gpio), "iomux-changed", gpio));
    }

    qdev_prop_set_uint16(DEVICE(&s->uart_irq), "num-lines", 2);
    qdev_realize(DEVICE(&s->uart_irq), NULL, &error_fatal);
    /* External input 5 corresponds to CPU IRQ5 in the LX106 overlay. */
    qdev_connect_gpio_out(DEVICE(&s->uart_irq), 0,
                          xtensa_get_extints(&s->cpu.env)[5]);
    for (int i = 0; i < ARRAY_SIZE(s->uart); i++) {
        DeviceState *uart = DEVICE(&s->uart[i]);
        SysBusDevice *busdev = SYS_BUS_DEVICE(uart);

        qdev_prop_set_chr(uart, "chardev", serial_hd(i));
        qdev_prop_set_bit(uart, "tx-only", i == 1);
        qdev_realize(uart, &s->periph_bus, &error_fatal);
        sysbus_mmio_map(busdev, 0,
                        i == 0 ? ESP8266_UART0_BASE : ESP8266_UART1_BASE);
        sysbus_connect_irq(busdev, 0,
                           qdev_get_gpio_in(DEVICE(&s->uart_irq), i));
    }
}

static void esp8266_soc_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = esp8266_soc_realize;
    dc->user_creatable = false;
}

static bool esp8266_executable_address(uint64_t address)
{
    return (address >= ESP8266_IRAM_BASE &&
            address < ESP8266_IRAM_BASE + ESP8266_IRAM_SIZE) ||
           (address >= ESP8266_ROM_BASE &&
            address < ESP8266_ROM_BASE + ESP8266_ROM_SIZE);
}

static void esp8266_machine_init(MachineState *machine)
{
    Esp8266SocState *s = &ESP8266_MACHINE(machine)->soc;
    DriveInfo *flash = drive_get(IF_MTD, 0, 0);

    if (machine->ram_size != 0) {
        error_report("esp8266: SRAM size is fixed; do not specify -m");
        exit(EXIT_FAILURE);
    }
    if (machine->firmware && machine->kernel_filename) {
        error_report("esp8266: choose either -bios ROM or -kernel ELF");
        exit(EXIT_FAILURE);
    }
    if (!machine->kernel_filename && !machine->firmware && !qtest_enabled()) {
        error_report("esp8266: -kernel requires a self-contained Xtensa ELF; "
                     "alternatively supply an explicit 64-KiB -bios ROM");
        exit(EXIT_FAILURE);
    }
    object_initialize_child(OBJECT(machine), "soc", s, TYPE_ESP8266_SOC);
    qdev_prop_set_bit(DEVICE(&s->sar), "allow-rom-clear",
                       ESP8266_MACHINE(machine)->rom_zero_clear);
    qdev_prop_set_bit(DEVICE(&s->sar), "clock-approx",
                       ESP8266_MACHINE(machine)->rtc_power_approx);
    qdev_prop_set_bit(DEVICE(&s->dport), "reset-approx",
                       ESP8266_MACHINE(machine)->rtc_power_approx);
    qdev_prop_set_bit(DEVICE(&s->cache), "flash-writable",
                       ESP8266_MACHINE(machine)->flash_writable);
    qdev_prop_set_bit(DEVICE(&s->rtc), "power-approx",
                       ESP8266_MACHINE(machine)->rtc_power_approx);
    if (flash) {
        qdev_prop_set_drive(DEVICE(&s->cache), "drive",
                            blk_by_legacy_dinfo(flash));
    }
    qdev_realize(DEVICE(s), NULL, &error_fatal);
    esp8266_machine_reset(s);

    if (machine->firmware) {
        if (get_image_size(machine->firmware) != ESP8266_ROM_SIZE) {
            error_report("esp8266: -bios must name an exact 64-KiB ROM image");
            exit(EXIT_FAILURE);
        }
        if (load_image_targphys(machine->firmware, ESP8266_ROM_BASE,
                                ESP8266_ROM_SIZE) != ESP8266_ROM_SIZE) {
            error_report("esp8266: cannot load the supplied ROM image");
            exit(EXIT_FAILURE);
        }
    }
    if (machine->kernel_filename) {
        uint64_t entry;
        ssize_t result = load_elf(machine->kernel_filename, NULL, NULL, NULL,
                                  &entry, NULL, NULL, NULL, 0, EM_XTENSA, 0, 0);

        if (result < 0) {
            error_report("esp8266: cannot load ELF: %s",
                         load_elf_strerror(result));
            exit(EXIT_FAILURE);
        }
        if (!esp8266_executable_address(entry)) {
            error_report("esp8266: ELF entry must be in modeled IRAM or ROM");
            exit(EXIT_FAILURE);
        }
        s->entry = entry;
        s->direct_boot = true;
    }
    qemu_register_reset(esp8266_machine_reset, s);
}

static bool esp8266_get_rom_zero_clear(Object *obj, Error **errp)
{
    return ESP8266_MACHINE(obj)->rom_zero_clear;
}

static void esp8266_set_rom_zero_clear(Object *obj, bool value, Error **errp)
{
    ESP8266_MACHINE(obj)->rom_zero_clear = value;
}

static bool esp8266_get_flash_writable(Object *obj, Error **errp)
{
    return ESP8266_MACHINE(obj)->flash_writable;
}

static void esp8266_set_flash_writable(Object *obj, bool value, Error **errp)
{
    Esp8266MachineState *s = ESP8266_MACHINE(obj);

    if (s->soc.parent_obj.realized) {
        error_setg(errp, "esp8266: flash-writable is a startup-only property");
        return;
    }
    s->flash_writable = value;
}

static bool esp8266_get_rtc_power_approx(Object *obj, Error **errp)
{
    return ESP8266_MACHINE(obj)->rtc_power_approx;
}

static void esp8266_set_rtc_power_approx(Object *obj, bool value, Error **errp)
{
    Esp8266MachineState *s = ESP8266_MACHINE(obj);

    if (s->soc.parent_obj.realized) {
        error_setg(errp,
                   "esp8266: rtc-power-approx is a startup-only property");
        return;
    }
    s->rtc_power_approx = value;
}

static void esp8266_machine_class_init(ObjectClass *klass, void *data)
{
    static const char *const valid_cpu_types[] = {
        XTENSA_CPU_TYPE_NAME("lx106"), NULL,
    };
    MachineClass *mc = MACHINE_CLASS(klass);

    mc->desc = "ESP8266 (experimental ELF/explicit ROM, untimed UART)";
    mc->init = esp8266_machine_init;
    mc->default_cpu_type = XTENSA_CPU_TYPE_NAME("lx106");
    mc->valid_cpu_types = valid_cpu_types;
    mc->min_cpus = mc->max_cpus = mc->default_cpus = 1;
    mc->default_ram_size = 0;
    mc->no_parallel = true;
    mc->no_floppy = true;
    mc->no_cdrom = true;
    mc->no_sdcard = true;
    object_class_property_add_bool(klass, "rom-zero-clear",
                                   esp8266_get_rom_zero_clear,
                                   esp8266_set_rom_zero_clear);
    object_class_property_set_description(klass, "rom-zero-clear",
        "Experimental: admit only observed ROM zero writes at SAR control");
    object_class_property_add_bool(klass, "flash-writable",
                                   esp8266_get_flash_writable,
                                   esp8266_set_flash_writable);
    object_class_property_set_description(klass, "flash-writable",
        "Enable NOR program/erase and cache refresh for an explicit writable image");
    object_class_property_add_bool(klass, "rtc-power-approx",
                                   esp8266_get_rtc_power_approx,
                                   esp8266_set_rtc_power_approx);
    object_class_property_set_description(klass, "rtc-power-approx",
        "Our unverified RTC/analog/DPORT reset approximation, not silicon behavior");
}

static const TypeInfo esp8266_types[] = {
    {
        .name = TYPE_ESP8266_SOC,
        .parent = TYPE_DEVICE,
        .instance_size = sizeof(Esp8266SocState),
        .instance_init = esp8266_soc_init,
        .class_init = esp8266_soc_class_init,
    }, {
        .name = TYPE_ESP8266_MACHINE,
        .parent = TYPE_MACHINE,
        .instance_size = sizeof(Esp8266MachineState),
        .class_init = esp8266_machine_class_init,
    },
};

DEFINE_TYPES(esp8266_types)
