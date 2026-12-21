/*
 * ESP32-C3 SoC and machine
 *
 * Copyright (c) 2019-2022 Espressif Systems (Shanghai) Co. Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 or
 * (at your option) any later version.
 */
#include "qemu/osdep.h"
#include "qemu/log.h"
#include "qemu/error-report.h"
#include "hw/qdev-properties.h"
#include "qemu/units.h"
#include "qemu/datadir.h"
#include "qapi/error.h"
#include "hw/hw.h"
#include "hw/boards.h"
#include "hw/loader.h"
#include "hw/riscv/riscv_hart.h"
#include "target/riscv/esp_cpu.h"
#include "hw/riscv/boot.h"
#include "hw/riscv/numa.h"
#include "sysemu/device_tree.h"
#include "sysemu/sysemu.h"
#include "sysemu/kvm.h"
#include "sysemu/runstate.h"
#include "sysemu/reset.h"
#include "ui/input.h"
#include "net/net.h"
#include "elf.h"
#include "hw/misc/esp32c3_reg.h"
#include "hw/misc/esp32c3_rtc_cntl.h"
#include "hw/misc/esp32c3_cache.h"
#include "hw/char/esp32c3_uart.h"
#include "hw/gpio/esp32c3_gpio.h"
#include "hw/nvram/esp32c3_efuse.h"
#include "hw/riscv/esp32c3_clk.h"
#include "hw/riscv/esp32c3_intmatrix.h"
#include "hw/misc/esp32c3_sha.h"
#include "hw/timer/esp32c3_timg.h"
#include "hw/timer/esp32c3_systimer.h"
#include "hw/ssi/esp32c3_spi.h"
#include "hw/misc/esp32c3_rtc_cntl.h"
#include "hw/misc/esp32c3_aes.h"
#include "hw/misc/esp32c3_rsa.h"
#include "hw/misc/esp32c3_hmac.h"
#include "hw/misc/esp32c3_ds.h"
#include "hw/misc/esp32c3_xts_aes.h"
#include "hw/misc/esp32c3_jtag.h"
#include "hw/dma/esp32c3_gdma.h"
#include "hw/display/ssd1306.h"
#include "hw/ssi/esp32c2_gpspi.h"
#include "hw/i2c/esp32c3_i2c.h"
#include "hw/net/can/esp32c3_twai.h"
#include "hw/audio/esp32c3_pcm.h"
#include "hw/net/esp32c3_wifi.h"
#include "hw/misc/esp32c3_radio.h"

#define ESP32C3_IO_WARNING          0

#define ESP32C3_RESET_ADDRESS       0x40000000
#define ESP32C3_RESET_GPIO_NAME     "esp32c3.machine.reset_gpio"
#define MB (1024*1024)


/* Optional active-low switches with independent keyboard sources per pin. */
static const struct {
    uint8_t gpio;
    QKeyCode keys[3];
} supermini_switches[] = {
    {  0, { Q_KEY_CODE_UP,    Q_KEY_CODE_W } },
    {  1, { Q_KEY_CODE_DOWN,  Q_KEY_CODE_S } },
    {  3, { Q_KEY_CODE_LEFT,  Q_KEY_CODE_A } },
    {  4, { Q_KEY_CODE_RIGHT, Q_KEY_CODE_D } },
    {  5, { Q_KEY_CODE_SPC,   Q_KEY_CODE_RET, Q_KEY_CODE_KP_ENTER } },
    { 20, { Q_KEY_CODE_X,     Q_KEY_CODE_U,   Q_KEY_CODE_ESC } },
};

/* Define a new "class" which derivates from "MachineState" */
struct Esp32C3MachineState {
    MachineState parent;

    /* Attributes specific to our class */
    EspRISCVCPU soc;
    BusState periph_bus;
    MemoryRegion iomem;

    qemu_irq cpu_reset;

    DeviceState *eth; /* Ethernet controller */
    ESP32C3IntMatrixState intmatrix;
    ESP32C3UARTState uart[ESP32C3_UART_COUNT];
    ESP32C3GPIOState gpio;
    ESP32C3CacheState cache;
    ESP32C3EfuseState efuse;
    ESP32C3ClockState clock;
    ESP32C3GdmaState gdma;
    ESP32C3AesState aes;
    ESP32C3ShaState sha;
    ESP32C3RsaState rsa;
    ESP32C3HmacState hmac;
    ESP32C3DsState ds;
    ESP32C3XtsAesState xts_aes;
    ESP32C3TimgState timg[2];
    ESP32C3SysTimerState systimer;
    ESP32C3SpiState spi1;
    ESP32C3RtcCntlState rtccntl;
    ESP32C3UsbJtagState jtag;
    Esp32C3I2CState i2c;
    Esp32C3TWAIState twai;
    Esp32C3PcmState pcm;
    Esp32C3WifiState wifi;
    Esp32C3RadioState radio;

    ESP32C2GpspiState spi2;
    bool default_peripherals;
    bool supermini_buttons;
    uint8_t key_sources[ARRAY_SIZE(supermini_switches)];
    /* Static strings selected by the validated machine properties. */
    const char *flash_model;
    unsigned flash_size_mb; /* Zero means infer capacity from the MTD image. */
    uint32_t syscon_wifi_clk_en;
};

/* Fake register used by ESP-IDF application to determine whether the code is running on real hardware or on QEMU */
#define A_SYSCON_ORIGIN_REG     0x3F8
#define A_SYSCON_WIFI_CLK_EN_REG 0x014
#define SYSCON_WIFI_CLK_EN_RESET 0xfffce030
/* Temporary macro for generating a random value from register SYSCON_RND_DATA_REG */
#define A_SYSCON_RND_DATA_REG   0x0B0

/* Temporary macro to mark the CPU as in non-debugging mode */
#define A_ASSIST_DEBUG_CORE_0_DEBUG_MODE_REG    0x098

/* Create a macro which defines the name of our new machine class */
#define TYPE_ESP32C3_MACHINE MACHINE_TYPE_NAME("esp32c3")

/* This will create a macro ESP32_MACHINE, which can be used to check and cast a generic MachineClass
 * to the specific class we defined above: Esp32C3MachineState. */
OBJECT_DECLARE_SIMPLE_TYPE(Esp32C3MachineState, ESP32C3_MACHINE)

/* Memory entries for ESP32-C3 */
enum MemoryRegions {
    ESP32C3_MEMREGION_IROM,
    ESP32C3_MEMREGION_DROM,
    ESP32C3_MEMREGION_DRAM,
    ESP32C3_MEMREGION_IRAM,
    ESP32C3_MEMREGION_RTCFAST,
    ESP32C3_MEMREGION_DCACHE,
    ESP32C3_MEMREGION_ICACHE,
};

#define ESP32C3_INTERNAL_SRAM0_SIZE (16*1024)

static const struct MemmapEntry {
    hwaddr base;
    hwaddr size;
} esp32c3_memmap[] = {
    [ESP32C3_MEMREGION_IROM]    = { 0x40000000,  0x60000 },
    [ESP32C3_MEMREGION_DROM]    = { 0x3ff00000,  0x20000 },
    [ESP32C3_MEMREGION_DRAM]    = { 0x3fc80000,  0x60000 },
    /* Merge SRAM0 and SRAM1 into a single entry */
    [ESP32C3_MEMREGION_IRAM]    = { 0x4037c000,  0x60000 + ESP32C3_INTERNAL_SRAM0_SIZE },
    [ESP32C3_MEMREGION_RTCFAST] = { 0x50000000,   0x2000 },
    [ESP32C3_MEMREGION_DCACHE]  = { 0x3c000000, 0x800000 },
    [ESP32C3_MEMREGION_ICACHE]  = { 0x42000000, 0x800000 },
};


static bool addr_in_range(hwaddr addr, hwaddr start, hwaddr end)
{
    return addr >= start && addr < end;
}

static uint64_t esp32c3_io_read(void *opaque, hwaddr addr, unsigned int size)
{
    Esp32C3MachineState *ms = ESP32C3_MACHINE(opaque);
    hwaddr absolute_addr = addr + ESP32C3_IO_START_ADDR;

    if (addr_in_range(addr + ESP32C3_IO_START_ADDR, DR_REG_RTC_I2C_BASE, DR_REG_RTC_I2C_BASE + 0x100)) {
        return (uint32_t) 0xffffff;
    } else if (absolute_addr == DR_REG_SYSCON_BASE +
                                A_SYSCON_WIFI_CLK_EN_REG) {
        return ms->syscon_wifi_clk_en;
    } else if (addr + ESP32C3_IO_START_ADDR == DR_REG_SYSCON_BASE + A_SYSCON_ORIGIN_REG) {
        /* Return "QEMU" as a 32-bit value */
        return 0x51454d55;
    } else if (addr + ESP32C3_IO_START_ADDR == DR_REG_SYSCON_BASE + A_SYSCON_RND_DATA_REG) {
        /* Return a random 32-bit value */
        static bool init = false;
        if (!init) {
            srand(time(NULL));
            init = true;
        }
        return rand();
    } else if (addr + ESP32C3_IO_START_ADDR == DR_REG_ASSIST_DEBUG_BASE + A_ASSIST_DEBUG_CORE_0_DEBUG_MODE_REG) {
        return 0;
    } else {
#if ESP32C3_IO_WARNING
        warn_report("[ESP32-C3] Unsupported read to $%08lx\n", ESP32C3_IO_START_ADDR + addr);
#endif
    }
    return 0;
}

static void esp32c3_io_write(void *opaque, hwaddr addr, uint64_t value, unsigned int size)
{
    Esp32C3MachineState *ms = ESP32C3_MACHINE(opaque);

    if (addr + ESP32C3_IO_START_ADDR == DR_REG_SYSCON_BASE +
                                             A_SYSCON_WIFI_CLK_EN_REG) {
        ms->syscon_wifi_clk_en = value;
        return;
    }
#if ESP32C3_IO_WARNING
        warn_report("[ESP32-C3] Unsupported write $%08lx = %08lx\n", ESP32C3_IO_START_ADDR + addr, value);
#endif
}


/* Define operations for I/OS */
static const MemoryRegionOps esp32c3_io_ops = {
    .read =  esp32c3_io_read,
    .write = esp32c3_io_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
};


/**
 * @brief Callback invoked when SoC's ESP32C3_RESET_GPIO_NAME pin is toggled
 */
static void esp32c3_reset_request(void* opaque, int n, int level)
{
    if (level) {
        ShutdownCause cause = SHUTDOWN_CAUSE_GUEST_RESET;
        qemu_system_reset_request(cause);
    }
}


static void esp32c3_init_spi_flash(Esp32C3MachineState *ms, BlockBackend* blk)
{
    DeviceState *spi_master = DEVICE(&ms->spi1);
    BusState* spi_bus = qdev_get_child_bus(spi_master, "spi");
    static const struct {
        unsigned size_mb;
        const char *legacy;
        const char *gd;
        const char *winbond;
    } models[] = {
        { 2, "w25x16", "gd25q16", "w25q16" },
        { 4, "gd25q32", "gd25q32", "w25q32" },
        { 8, "gd25q64", "gd25q64", "w25q64" },
        { 16, "is25lp128", "gd25q128", "w25q128" },
    };
    const char *flash_model = NULL;
    int64_t image_size = blk_getlength(blk);

    if (ms->flash_size_mb && image_size != (int64_t)ms->flash_size_mb * MB) {
        error_report("esp32c3: MTD image size must match flash-size=%uM",
                     ms->flash_size_mb);
        exit(EXIT_FAILURE);
    }
    for (size_t i = 0; i < ARRAY_SIZE(models); i++) {
        if (image_size == (int64_t)models[i].size_mb * MB) {
            flash_model = !strcmp(ms->flash_model, "gd25q") ? models[i].gd :
                          !strcmp(ms->flash_model, "w25q") ? models[i].winbond :
                          models[i].legacy;
            break;
        }
    }
    if (!flash_model) {
        error_report("esp32c3: MTD image must be exactly 2, 4, 8 or 16 MiB");
        exit(EXIT_FAILURE);
    }

    /* Create the SPI flash model */
    DeviceState *flash_dev = qdev_new(flash_model);
    qdev_prop_set_drive(flash_dev, "drive", blk);
    qdev_prop_set_bit(flash_dev, "byte-dummy-cycles", true);
    qdev_prop_set_uint8(flash_dev, "cs", 1);

    /* Realize the SPI flash, its "drive" (blk) property must already be set! */
    qdev_realize(flash_dev, spi_bus, &error_fatal);
    qdev_connect_gpio_out_named(spi_master, SSI_GPIO_CS, 0,
                                qdev_get_gpio_in_named(flash_dev, SSI_GPIO_CS, 0));
}


static void esp32c3_init_openeth(Esp32C3MachineState *ms)
{
    MemoryRegion* mr = NULL;
    SysBusDevice* sbd = NULL;

    MemoryRegion* sys_mem = get_system_memory();

    /* Create a new OpenCores Ethernet component */
    DeviceState* open_eth_dev = qemu_create_nic_device("open_eth", false, NULL);
    if (!open_eth_dev) {
        return;
    }

    ms->eth = open_eth_dev;

    sbd = SYS_BUS_DEVICE(open_eth_dev);
    sysbus_realize(sbd, &error_fatal);

    /* OpenCores Ethernet has two memory regions: one for registers and one for descriptors,
        * we need to provide one I/O range for each of them */
    mr = sysbus_mmio_get_region(sbd, 0);
    memory_region_add_subregion_overlap(sys_mem, DR_REG_EMAC_BASE, mr, 0);
    mr = sysbus_mmio_get_region(sbd, 1);
    memory_region_add_subregion_overlap(sys_mem, DR_REG_EMAC_BASE + 0x400, mr, 0);

    sysbus_connect_irq(sbd, 0,
                        qdev_get_gpio_in(DEVICE(&ms->intmatrix), ETS_ETH_MAC_INTR_SOURCE));

}


static void esp32c3_load_firmware(MachineState *machine)
{
    Esp32C3MachineState *ms = ESP32C3_MACHINE(machine);
    const char *bios_filename = NULL;

    if (machine->firmware) {
        bios_filename = machine->firmware;
    }

    if (machine->kernel_filename) {
        if (bios_filename) {
            qemu_log("Warning: both -bios and -kernel arguments specified. Only loading the the -kernel file.\n");
        }
        bios_filename = machine->kernel_filename;
    }

    if (bios_filename) {
        /* Since EspRISCVCPU doens't have a RISCVHartArrayState field, let's bake one on the stack. It will only be
         * used to get the type of the RISC-V CPU (32 or 64 bits) in `riscv_load_kernel` */
        RISCVHartArrayState hart = {
            .harts = &ms->soc.parent_obj,
            .num_harts = 1,
        };

        /* The function `riscv_load_kernel` won't load the ELF file at its entry point, so we have to look
         * for the ELF entry point manually here */
        uint64_t elf_entry = ESP32C3_RESET_ADDRESS;

        /* The entry point address should be populated regardless of the return value */
        load_elf_ram_sym(bios_filename, NULL, NULL, NULL,
                        &elf_entry, NULL, NULL, NULL, 0,
                        EM_RISCV, 1, 0, NULL, false, NULL);

        /* On failure, riscv_load_kernel exits the program */
        qemu_log("Loading kernel at address 0x%08" PRIx64 "\n", elf_entry);
        riscv_load_kernel(machine, &hart, elf_entry, false, NULL);
        if (elf_entry != ESP32C3_RESET_ADDRESS) {
            qdev_prop_set_uint64(DEVICE(&ms->soc), "resetvec", elf_entry);
        }
    } else {
        /* Open and load the "bios", which is the ROM binary, also named "first stage bootloader" */
        char *rom_binary = qemu_find_file(QEMU_FILE_TYPE_BIOS, "esp32c3-rom.bin");
        if (rom_binary == NULL) {
            error_report("Error: -bios argument not set, and ROM code binary not found (1)");
            exit(1);
        }

        /* Load ROM file at the reset address */
        int size = load_image_targphys_as(rom_binary, ESP32C3_RESET_ADDRESS, 0x60000, CPU(&ms->soc)->as);
        if (size < 0) {
            error_report("Error: could not load ROM binary '%s'", rom_binary);
            exit(1);
        }

        g_free(rom_binary);
    }
}


static void supermini_release(void *opaque)
{
    Esp32C3MachineState *ms = opaque;

    memset(ms->key_sources, 0, sizeof(ms->key_sources));
    for (size_t i = 0; i < ARRAY_SIZE(supermini_switches); i++) {
        esp32_gpio_set_input(&ms->gpio.parent, supermini_switches[i].gpio, 1);
    }
}

static void supermini_runstate(void *opaque, bool running, RunState state)
{
    /* The input core can discard key-up events while the VM is stopped. */
    if (!running) {
        supermini_release(opaque);
    }
}

static void supermini_key(DeviceState *dev, QemuConsole *src, InputEvent *event)
{
    Esp32C3MachineState *ms = container_of(ESP32C3_GPIO(dev),
                                          Esp32C3MachineState, gpio);
    InputKeyEvent *key = event->u.key.data;
    int code = qemu_input_key_value_to_qcode(key->key);

    if (code <= Q_KEY_CODE_UNMAPPED) {
        return;
    }
    for (size_t i = 0; i < ARRAY_SIZE(supermini_switches); i++) {
        for (size_t j = 0; j < ARRAY_SIZE(supermini_switches[i].keys); j++) {
            if (supermini_switches[i].keys[j] == code) {
                if (key->down) {
                    ms->key_sources[i] |= 1u << j;
                } else {
                    ms->key_sources[i] &= ~(1u << j);
                }
                esp32_gpio_set_input(&ms->gpio.parent, supermini_switches[i].gpio,
                                     !ms->key_sources[i]);
                return;
            }
        }
    }
}

static const QemuInputHandler supermini_keyboard = {
    .name = "ESP32-C3 SuperMini switches",
    .mask = INPUT_EVENT_MASK_KEY,
    .event = supermini_key,
};

static bool supermini_buttons_get(Object *obj, Error **errp)
{
    return ESP32C3_MACHINE(obj)->supermini_buttons;
}

static void supermini_buttons_set(Object *obj, bool value, Error **errp)
{
    ESP32C3_MACHINE(obj)->supermini_buttons = value;
}

static void esp32c3_machine_init(MachineState *machine)
{
    /* First thing to do is to check if a drive format and a file ahve been passed through the command line.
     * In fact, we will emulate the SPI flash if `if=mtd` was given. To know this, we will need to use the
     * Global API's function `driver_get`. */
    BlockBackend* blk = NULL;
    DriveInfo *dinfo = drive_get(IF_MTD, 0, 0);
    if (dinfo) {
        /* MTD was given! We need to initialize and emulate SPI flash */
        qemu_log("Adding SPI flash device\n");
        blk = blk_by_legacy_dinfo(dinfo);
    } else {
        qemu_log("Not initializing SPI Flash\n");
    }

    /* Re-use the macro that checks and casts any generic/parent class to the real child instance */
    Esp32C3MachineState *ms = ESP32C3_MACHINE(machine);

    /* Initialize SoC */
    object_initialize_child(OBJECT(ms), "soc", &ms->soc, TYPE_ESP_RISCV_CPU);
    /* ESP32-C3 TRM v1.4, Register 1.6: RV32IMC plus U (misa 0x40101104).
     * TCG post-init installs generic RV32 defaults after esp_cpu_init(), so
     * select the C3 capabilities through properties before parent realize.
     * Keep this board-specific: other Espressif cores have different ISAs. */
    object_property_set_bool(OBJECT(&ms->soc), "i", true, &error_fatal);
    object_property_set_bool(OBJECT(&ms->soc), "m", true, &error_fatal);
    object_property_set_bool(OBJECT(&ms->soc), "c", true, &error_fatal);
    object_property_set_bool(OBJECT(&ms->soc), "u", true, &error_fatal);
    object_property_set_bool(OBJECT(&ms->soc), "a", false, &error_fatal);
    object_property_set_bool(OBJECT(&ms->soc), "d", false, &error_fatal);
    object_property_set_bool(OBJECT(&ms->soc), "f", false, &error_fatal);
    object_property_set_bool(OBJECT(&ms->soc), "h", false, &error_fatal);
    object_property_set_bool(OBJECT(&ms->soc), "s", false, &error_fatal);
    /* Restore the existing ESP intent after generic multi-ext defaults;
     * these require the A/F extensions that the C3 does not implement. */
    object_property_set_bool(OBJECT(&ms->soc), "zawrs", false, &error_fatal);
    object_property_set_bool(OBJECT(&ms->soc), "zfa", false, &error_fatal);
    qdev_prop_set_uint64(DEVICE(&ms->soc), "resetvec", ESP32C3_RESET_ADDRESS);

    /* Initialize the memory mapping */
    const struct MemmapEntry *memmap = esp32c3_memmap;
    MemoryRegion *sys_mem = get_system_memory();

    /* Initialize the IROM */
    MemoryRegion *irom = g_new(MemoryRegion, 1);
    memory_region_init_rom(irom, NULL, "esp32c3.irom", memmap[ESP32C3_MEMREGION_IROM].size, &error_fatal);
    memory_region_add_subregion(sys_mem, memmap[ESP32C3_MEMREGION_IROM].base, irom);

    /* Initialize the DROM as an alias to IROM. */
    MemoryRegion *drom = g_new(MemoryRegion, 1);
    const hwaddr offset_in_orig = 0x40000;
    memory_region_init_alias(drom, NULL, "esp32c3.drom", irom, offset_in_orig, memmap[ESP32C3_MEMREGION_DROM].size);
    memory_region_add_subregion(sys_mem, memmap[ESP32C3_MEMREGION_DROM].base, drom);

    /* Initialize the IRAM */
    MemoryRegion *iram = g_new(MemoryRegion, 1);
    memory_region_init_ram(iram, NULL, "esp32c3.iram", memmap[ESP32C3_MEMREGION_IRAM].size, &error_fatal);
    memory_region_add_subregion(sys_mem, memmap[ESP32C3_MEMREGION_IRAM].base, iram);

    /* Initialize DRAM as an alias to IRAM (not including Internal SRAM 0) */
    MemoryRegion *dram = g_new(MemoryRegion, 1);
    /* DRAM mirrors IRAM for SRAM 1, skip the SRAM 0 area */
    memory_region_init_alias(dram, NULL, "esp32c3.dram", iram,
                             ESP32C3_INTERNAL_SRAM0_SIZE, memmap[ESP32C3_MEMREGION_DRAM].size);
    memory_region_add_subregion(sys_mem, memmap[ESP32C3_MEMREGION_DRAM].base, dram);

    /* Initialize RTC Fast Memory as regular RAM */
    MemoryRegion *rtcram = g_new(MemoryRegion, 1);
    memory_region_init_ram(rtcram, NULL, "esp32c3.rtcram", memmap[ESP32C3_MEMREGION_RTCFAST].size, &error_fatal);
    memory_region_add_subregion(sys_mem, memmap[ESP32C3_MEMREGION_RTCFAST].base, rtcram);

    esp32c3_load_firmware(machine);

    qdev_realize(DEVICE(&ms->soc), NULL, &error_fatal);

    ms->syscon_wifi_clk_en = SYSCON_WIFI_CLK_EN_RESET;
    memory_region_init_io(&ms->iomem, OBJECT(&ms->soc), &esp32c3_io_ops,
                          ms, "esp32c3.iomem", 0xd1000);
    memory_region_add_subregion(sys_mem, ESP32C3_IO_START_ADDR, &ms->iomem);


    /* Initialize the peripheral bus */
    qbus_init(&ms->periph_bus, sizeof(ms->periph_bus),
              TYPE_SYSTEM_BUS, DEVICE(&ms->soc), "esp32c3-periph-bus");

    /* Initialize the main I/O of the CPU that waits for "reset" requests */
    qdev_init_gpio_in_named(DEVICE(&ms->soc), esp32c3_reset_request, ESP32C3_RESET_GPIO_NAME, 1);

    /* Initialize the I/O peripherals */
    for (int i = 0; i < ESP32C3_UART_COUNT; ++i) {
        char name[16];
        snprintf(name, sizeof(name), "uart%d", i);
        object_initialize_child(OBJECT(machine), name, &ms->uart[i], TYPE_ESP32C3_UART);

        snprintf(name, sizeof(name), "serial%d", i);
        object_property_add_alias(OBJECT(machine), name, OBJECT(&ms->uart[i]), "chardev");
        qdev_prop_set_chr(DEVICE(&ms->uart[i]), "chardev", serial_hd(i));
    }

    object_initialize_child(OBJECT(machine), "intmatrix", &ms->intmatrix, TYPE_ESP32C3_INTMATRIX);
    object_initialize_child(OBJECT(machine), "gpio", &ms->gpio, TYPE_ESP32C3_GPIO);
    object_initialize_child(OBJECT(machine), "extmem", &ms->cache, TYPE_ESP32C3_CACHE);
    object_initialize_child(OBJECT(machine), "efuse", &ms->efuse, TYPE_ESP32C3_EFUSE);
    object_initialize_child(OBJECT(machine), "clock", &ms->clock, TYPE_ESP32C3_CLOCK);
    object_initialize_child(OBJECT(machine), "sha", &ms->sha, TYPE_ESP32C3_SHA);
    object_initialize_child(OBJECT(machine), "aes", &ms->aes, TYPE_ESP32C3_AES);
    object_initialize_child(OBJECT(machine), "gdma", &ms->gdma, TYPE_ESP32C3_GDMA);
    object_initialize_child(OBJECT(machine), "rsa", &ms->rsa, TYPE_ESP32C3_RSA);
    object_initialize_child(OBJECT(machine), "hmac", &ms->hmac, TYPE_ESP32C3_HMAC);
    object_initialize_child(OBJECT(machine), "ds", &ms->ds, TYPE_ESP32C3_DS);
    object_initialize_child(OBJECT(machine), "xts_aes", &ms->xts_aes, TYPE_ESP32C3_XTS_AES);
    object_initialize_child(OBJECT(machine), "timg0", &ms->timg[0], TYPE_ESP32C3_TIMG);
    object_initialize_child(OBJECT(machine), "timg1", &ms->timg[1], TYPE_ESP32C3_TIMG);
    object_initialize_child(OBJECT(machine), "systimer", &ms->systimer, TYPE_ESP32C3_SYSTIMER);
    object_initialize_child(OBJECT(machine), "spi1", &ms->spi1, TYPE_ESP32C3_SPI);
    object_initialize_child(OBJECT(machine), "rtccntl", &ms->rtccntl, TYPE_ESP32C3_RTC_CNTL);
    object_initialize_child(OBJECT(machine), "jtag", &ms->jtag, TYPE_ESP32C3_JTAG);
    object_initialize_child(OBJECT(machine), "i2c", &ms->i2c,
                            TYPE_ESP32C3_I2C);
    object_initialize_child(OBJECT(machine), "twai", &ms->twai, TYPE_ESP32C3_TWAI);
    object_initialize_child(OBJECT(machine), "pcm", &ms->pcm, TYPE_ESP32C3_PCM);
    object_initialize_child(OBJECT(machine), "wifi", &ms->wifi,
                            TYPE_ESP32C3_WIFI);
    object_initialize_child(OBJECT(machine), "radio", &ms->radio,
                            TYPE_ESP32C3_RADIO);

    /* Realize all the I/O peripherals we depend on */

    /* Interrupt matrix realization */
    DeviceState* intmatrix_dev = DEVICE(&ms->intmatrix);
    {
        /* Store the current Machine CPU in the interrupt matrix */
        object_property_set_link(OBJECT(&ms->intmatrix), "cpu", OBJECT(&ms->soc), &error_abort);
        sysbus_realize(SYS_BUS_DEVICE(&ms->intmatrix), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->intmatrix), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_INTERRUPT_BASE, mr, 0);

        /* Connect all the interrupt matrix 31 output lines to the CPU 31 input IRQ lines.
         * The lines are indexed starting at 1.
         */
        for (int i = 0; i <= ESP32C3_CPU_INT_COUNT; i++) {
            qemu_irq cpu_input = qdev_get_gpio_in_named(DEVICE(&ms->soc), ESP_CPU_IRQ_LINES_NAME, i);
            qdev_connect_gpio_out_named(intmatrix_dev, ESP32C3_INT_MATRIX_OUTPUT_NAME, i, cpu_input);
        }
    }

    /* Initialize OpenCores Ethernet controller now sicne it requires the interrupt matrix */
    esp32c3_init_openeth(ms);

    /* ESP32-C3 Wi-Fi MAC register and DMA interface. */
    {
        MemoryRegion *mr;
        NICInfo *nd = qemu_find_nic_info(TYPE_ESP32C3_WIFI, true, NULL);

        ms->wifi.radio = &ms->radio;
        if (nd) {
            qdev_set_nic_properties(DEVICE(&ms->wifi), nd);
        }
        sysbus_realize(SYS_BUS_DEVICE(&ms->wifi), &error_fatal);
        mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->wifi), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_WIFI_BASE, mr, 0);
        sysbus_connect_irq(
            SYS_BUS_DEVICE(&ms->wifi), 0,
            qdev_get_gpio_in(intmatrix_dev, ETS_WIFI_MAC_INTR_SOURCE));
    }

    /* Closed ESP-IDF Wi-Fi libraries poll these radio hardware banks. */
    {
        static const hwaddr base[ESP32C3_RADIO_REGION_COUNT] = {
            [ESP32C3_RADIO_REGION_ANA] = DR_REG_RTC_I2C_BASE,
            [ESP32C3_RADIO_REGION_PHYA] = DR_REG_PHYA_BASE,
            [ESP32C3_RADIO_REGION_FE] = DR_REG_FE_BASE,
            [ESP32C3_RADIO_REGION_PWR] = DR_REG_PWR_MANAGER_BASE,
        };
        int i;

        sysbus_realize(SYS_BUS_DEVICE(&ms->radio), &error_fatal);
        for (i = 0; i < ESP32C3_RADIO_REGION_COUNT; i++) {
            MemoryRegion *mr = sysbus_mmio_get_region(
                SYS_BUS_DEVICE(&ms->radio), i);

            memory_region_add_subregion_overlap(sys_mem, base[i], mr, 0);
        }
    }

    /* USB Serial JTAG realization */
    {
        sysbus_realize(SYS_BUS_DEVICE(&ms->jtag), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->jtag), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_USB_SERIAL_JTAG_BASE, mr, 0);
    }

    /* RTC CNTL realization */
    {
        sysbus_realize(SYS_BUS_DEVICE(&ms->rtccntl), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->rtccntl), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_RTCCNTL_BASE, mr, 0);
        /* Connect CNTL's reset-request GPIO to the SoC's reset GPIO */
        qdev_connect_gpio_out_named(DEVICE(&ms->rtccntl), ESP32C3_RTC_CPU_RESET_GPIO, 0,
                                    qdev_get_gpio_in_named(DEVICE(&ms->soc), ESP32C3_RESET_GPIO_NAME, 0));
    }

    /* SPI1 controller (SPI Flash) */
    {
        ms->spi1.xts_aes = &ms->xts_aes;
        sysbus_realize(SYS_BUS_DEVICE(&ms->spi1), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->spi1), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_SPI1_BASE, mr, 0);
        if (blk) {
            esp32c3_init_spi_flash(ms, blk);
        } else if (ms->flash_size_mb || strcmp(ms->flash_model, "auto")) {
            error_report("esp32c3: flash-model/flash-size require an MTD drive");
            exit(EXIT_FAILURE);
        }
    }

    for (int i = 0; i < ESP32C3_UART_COUNT; ++i) {
        const hwaddr uart_base[] = { DR_REG_UART_BASE, DR_REG_UART1_BASE };
        sysbus_realize(SYS_BUS_DEVICE(&ms->uart[i]), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->uart[i]), 0);
        memory_region_add_subregion_overlap(sys_mem, uart_base[i], mr, 0);
        sysbus_connect_irq(SYS_BUS_DEVICE(&ms->uart[i]), 0,
                           qdev_get_gpio_in(intmatrix_dev, ETS_UART0_INTR_SOURCE + i));
    }

    /* GPIO realization */
    {
        qdev_prop_set_bit(DEVICE(&ms->gpio), "matrix-enabled",
                          !ms->default_peripherals);
        qdev_prop_set_bit(DEVICE(&ms->gpio),"matrix-c3",true);
        qdev_prop_set_uint32(DEVICE(&ms->gpio),"pin-count",22);
        sysbus_realize(SYS_BUS_DEVICE(&ms->gpio), &error_fatal);
        if (ms->supermini_buttons) {
            if (ms->default_peripherals) {
                error_report("supermini-buttons requires default-peripherals=off "
                             "(GPIO5 conflicts with the onboard OLED)");
                exit(EXIT_FAILURE);
            }
            supermini_release(ms);
            qemu_register_reset(supermini_release, ms);
            qemu_add_vm_change_state_handler(supermini_runstate, ms);
            qemu_input_handler_register(DEVICE(&ms->gpio), &supermini_keyboard);
        }
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->gpio), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_GPIO_BASE, mr, 0);
    }

    memory_region_add_subregion_overlap(sys_mem,0x60009000,
        sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->gpio),1),0);

    /* (Extmem) Cache realization */
    {
        if (blk) {
            ms->cache.flash_blk = blk;
        }
        ms->cache.xts_aes = &ms->xts_aes;
        sysbus_realize(SYS_BUS_DEVICE(&ms->cache), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->cache), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_EXTMEM_BASE, mr, 0);

        memory_region_add_subregion_overlap(sys_mem, ms->cache.dcache_base, &ms->cache.dcache, 0);
        memory_region_add_subregion_overlap(sys_mem, ms->cache.icache_base, &ms->cache.icache, 0);
    }

    /* eFuses realization */
    {
        sysbus_realize(SYS_BUS_DEVICE(&ms->efuse), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->efuse), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_EFUSE_BASE, mr, 0);
        sysbus_connect_irq(SYS_BUS_DEVICE(&ms->efuse), 0,
                       qdev_get_gpio_in(intmatrix_dev, ETS_EFUSE_INTR_SOURCE));
    }

    /* System clock realization */
    {
        sysbus_realize(SYS_BUS_DEVICE(&ms->clock), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->clock), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_SYSTEM_BASE, mr, 0);
        /* Connect the IRQ lines to the interrupt matrix */
        for (int i = 0; i < ESP32C3_SYSTEM_CPU_INTR_COUNT; i++) {
            sysbus_connect_irq(SYS_BUS_DEVICE(&ms->clock), i,
                           qdev_get_gpio_in(intmatrix_dev, ETS_FROM_CPU_INTR0_SOURCE + i));
        }
    }

    /* Timer Groups realization */
    {
        sysbus_realize(SYS_BUS_DEVICE(&ms->timg[0]), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->timg[0]), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_TIMERGROUP0_BASE, mr, 0);
        /* Connect the T0 interrupt line to the interrupt matrix */
        qdev_connect_gpio_out_named(DEVICE(&ms->timg[0]), ESP32C3_T0_IRQ_INTERRUPT, 0,
                                    qdev_get_gpio_in(intmatrix_dev, ETS_TG0_T0_LEVEL_INTR_SOURCE));
        /* Connect the Watchdog interrupt line to the interrupt matrix */
        qdev_connect_gpio_out_named(DEVICE(&ms->timg[0]), ESP32C3_WDT_IRQ_INTERRUPT, 0,
                                    qdev_get_gpio_in(intmatrix_dev, ETS_TG0_WDT_LEVEL_INTR_SOURCE));
        /* Connect the Watchdog reset request to the CNTL's WDT0 line */
        qdev_connect_gpio_out_named(DEVICE(&ms->timg[0]), ESP32C3_WDT_IRQ_RESET, 0,
                                    qdev_get_gpio_in(DEVICE(&ms->rtccntl), ESP32C3_TG0WDT_SYS_RESET));

    }
    {
        sysbus_realize(SYS_BUS_DEVICE(&ms->timg[1]), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->timg[1]), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_TIMERGROUP1_BASE, mr, 0);
        /* Connect the T0 interrupt line to the interrupt matrix */
        qdev_connect_gpio_out_named(DEVICE(&ms->timg[1]), ESP32C3_T0_IRQ_INTERRUPT, 0,
                                    qdev_get_gpio_in(intmatrix_dev, ETS_TG1_T0_LEVEL_INTR_SOURCE));
        qdev_connect_gpio_out_named(DEVICE(&ms->timg[1]), ESP32C3_WDT_IRQ_INTERRUPT, 0,
                                    qdev_get_gpio_in(intmatrix_dev, ETS_TG1_WDT_LEVEL_INTR_SOURCE));
        qdev_connect_gpio_out_named(DEVICE(&ms->timg[1]), ESP32C3_WDT_IRQ_RESET, 0,
                                    qdev_get_gpio_in(DEVICE(&ms->rtccntl), ESP32C3_TG1WDT_SYS_RESET));
    }

    /* System timer */
    {
        sysbus_realize(SYS_BUS_DEVICE(&ms->systimer), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->systimer), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_SYSTIMER_BASE, mr, 0);
        for (int i = 0; i < ESP_SYSTIMER_IRQ_COUNT; i++) {
            sysbus_connect_irq(SYS_BUS_DEVICE(&ms->systimer), i,
                           qdev_get_gpio_in(intmatrix_dev, ETS_SYSTIMER_TARGET0_EDGE_INTR_SOURCE + i));
        }
    }

    /* GDMA Realization */
    {
        object_property_set_link(OBJECT(&ms->gdma), "soc_mr", OBJECT(dram), &error_abort);
        sysbus_realize(SYS_BUS_DEVICE(&ms->gdma), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->gdma), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_GDMA_BASE, mr, 0);
        /* On the ESP32-C3, both IN and OUT channels are connected to the same Connect the IRQs to the Interrupt Matrix */
        for (int i = 0; i < ESP32C3_GDMA_CHANNEL_COUNT; i++) {
            qdev_connect_gpio_out_named(DEVICE(&ms->gdma), ESP_GDMA_IRQ_IN_NAME, i,
                                        qdev_get_gpio_in(intmatrix_dev, ETS_DMA_CH0_INTR_SOURCE + i));
            qdev_connect_gpio_out_named(DEVICE(&ms->gdma), ESP_GDMA_IRQ_OUT_NAME, i,
                                        qdev_get_gpio_in(intmatrix_dev, ETS_DMA_CH0_INTR_SOURCE + i));
        }

    }

    /* SHA realization */
    {
        ms->sha.parent.gdma = ESP_GDMA(&ms->gdma);
        sysbus_realize(SYS_BUS_DEVICE(&ms->sha), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->sha), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_SHA_BASE, mr, 0);
        sysbus_connect_irq(SYS_BUS_DEVICE(&ms->sha), 0,
                           qdev_get_gpio_in(intmatrix_dev, ETS_SHA_INTR_SOURCE));
    }

    /* AES realization */
    {
        ms->aes.parent.gdma = ESP_GDMA(&ms->gdma);
        sysbus_realize(SYS_BUS_DEVICE(&ms->aes), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->aes), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_AES_BASE, mr, 0);
        sysbus_connect_irq(SYS_BUS_DEVICE(&ms->aes), 0,
                           qdev_get_gpio_in(intmatrix_dev, ETS_AES_INTR_SOURCE));
    }

    /* RSA realization */
    {
        sysbus_realize(SYS_BUS_DEVICE(&ms->rsa), &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->rsa), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_RSA_BASE, mr, 0);
        sysbus_connect_irq(SYS_BUS_DEVICE(&ms->rsa), 0,
                           qdev_get_gpio_in(intmatrix_dev, ETS_RSA_INTR_SOURCE));
    }

    /* HMAC realization */
    {
        ms->hmac.parent.efuse = ESP_EFUSE(&ms->efuse);
        qdev_realize(DEVICE(&ms->hmac), &ms->periph_bus, &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->hmac), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_HMAC_BASE, mr, 0);
    }

    /* Digital Signature realization */
    {
        ms->ds.parent.hmac = ESP_HMAC(&ms->hmac);
        ms->ds.parent.aes = ESP_AES(&ms->aes);
        ms->ds.parent.rsa = ESP_RSA(&ms->rsa);
        ms->ds.parent.sha = ESP_SHA(&ms->sha);
        qdev_realize(DEVICE(&ms->ds), &ms->periph_bus, &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->ds), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_DIGITAL_SIGNATURE_BASE, mr, 0);
    }

    /* XTS-AES realization */
    {
        ms->xts_aes.efuse = ESP_EFUSE(&ms->efuse);
        ms->xts_aes.clock = &ms->clock;
        qdev_realize(DEVICE(&ms->xts_aes), &ms->periph_bus, &error_fatal);
        MemoryRegion *mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->xts_aes), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_AES_XTS_BASE, mr, 0);
    }

    object_initialize_child(OBJECT(machine),"spi2",&ms->spi2,TYPE_ESP32C2_GPSPI);
    DEVICE(&ms->spi2)->id = g_strdup("spi2");
    ms->spi2.gdma = ESP_GDMA(&ms->gdma);
    sysbus_realize(SYS_BUS_DEVICE(&ms->spi2),&error_fatal);
    memory_region_add_subregion_overlap(sys_mem,DR_REG_SPI2_BASE,
        sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->spi2),0),0);
    sysbus_connect_irq(SYS_BUS_DEVICE(&ms->spi2),0,qdev_get_gpio_in(intmatrix_dev,ETS_SPI2_INTR_SOURCE));
    for (unsigned i=0;i<6;i++) qdev_connect_gpio_out_named(DEVICE(&ms->spi2),SSI_GPIO_CS,i,
        qdev_get_gpio_in_named(DEVICE(&ms->gpio),"func-in",68+i));

    /* I2C controller and the board's 72x40 SSD1306 panel. */
    {
        DeviceState *oled;
        MemoryRegion *mr;

        DEVICE(&ms->i2c)->id = g_strdup("i2c0");
        sysbus_realize(SYS_BUS_DEVICE(&ms->i2c), &error_fatal);
        mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->i2c), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_I2C_EXT_BASE,
                                            mr, 0);
        sysbus_connect_irq(
            SYS_BUS_DEVICE(&ms->i2c), 0,
            qdev_get_gpio_in(DEVICE(&ms->intmatrix),
                             ETS_I2C_EXT0_INTR_SOURCE));

        if (ms->default_peripherals) {
            /* Preserve the original board attachment in legacy mode. */
            oled = DEVICE(i2c_slave_new(TYPE_SSD1306, 0x3c));
            qdev_prop_set_uint32(oled, "visible-width", 72);
            qdev_prop_set_uint32(oled, "visible-height", 40);
            qdev_prop_set_uint32(oled, "column-offset", 28);
            qdev_prop_set_uint32(oled, "magnify", 4);
            i2c_slave_realize_and_unref(I2C_SLAVE(oled), ms->i2c.bus,
                                       &error_fatal);
        }
    }

    /* QEMU-only signed 16-bit, 48 kHz stereo PCM output. */
    {
        if (machine->audiodev) {
            qdev_prop_set_string(DEVICE(&ms->pcm), "audiodev",
                                 machine->audiodev);
        }
        sysbus_realize(SYS_BUS_DEVICE(&ms->pcm), &error_fatal);
        MemoryRegion *mr =
            sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->pcm), 0);
        memory_region_add_subregion_overlap(sys_mem, DR_REG_I2S0_BASE, mr, 0);
    }

    /* TWAI peripheral realization */
    sysbus_realize(SYS_BUS_DEVICE(&ms->twai), &error_fatal);
    MemoryRegion *twai_mr = sysbus_mmio_get_region(SYS_BUS_DEVICE(&ms->twai), 0);
    memory_region_add_subregion_overlap(sys_mem, DR_REG_TWAI_BASE, twai_mr, 0);
    sysbus_connect_irq(SYS_BUS_DEVICE(&ms->twai), 0,
                       qdev_get_gpio_in(DEVICE(&ms->intmatrix), ETS_TWAI_INTR_SOURCE));
}


static bool esp32c3_defaults_get(Object *obj, Error **errp)
{ return ESP32C3_MACHINE(obj)->default_peripherals; }
static void esp32c3_defaults_set(Object *obj, bool value, Error **errp)
{ ESP32C3_MACHINE(obj)->default_peripherals = value; }
static char *esp32c3_flash_model_get(Object *obj, Error **errp)
{
    return g_strdup(ESP32C3_MACHINE(obj)->flash_model);
}

static void esp32c3_flash_model_set(Object *obj, const char *value, Error **errp)
{
    static const char *const names[] = { "auto", "gd25q", "w25q" };

    for (size_t i = 0; i < ARRAY_SIZE(names); i++) {
        if (!strcmp(value, names[i])) {
            ESP32C3_MACHINE(obj)->flash_model = names[i];
            return;
        }
    }
    error_setg(errp, "flash-model must be auto, gd25q or w25q");
}

static char *esp32c3_flash_size_get(Object *obj, Error **errp)
{
    unsigned size = ESP32C3_MACHINE(obj)->flash_size_mb;
    return size ? g_strdup_printf("%uM", size) : g_strdup("auto");
}

static void esp32c3_flash_size_set(Object *obj, const char *value, Error **errp)
{
    static const char *const sizes[] = { "auto", "2M", "4M", "8M", "16M" };
    static const unsigned capacities[] = { 0, 2, 4, 8, 16 };

    for (size_t i = 0; i < ARRAY_SIZE(sizes); i++) {
        if (!strcmp(value, sizes[i])) {
            ESP32C3_MACHINE(obj)->flash_size_mb = capacities[i];
            return;
        }
    }
    error_setg(errp, "flash-size must be auto, 2M, 4M, 8M or 16M (MiB)");
}

static void esp32c3_instance_init(Object *obj)
{
    Esp32C3MachineState *ms = ESP32C3_MACHINE(obj);

    ms->default_peripherals = true;
    ms->flash_model = "auto";
}

/* Initialize machine type */
static void esp32c3_machine_class_init(ObjectClass *oc, void *data)
{
    MachineClass *mc = MACHINE_CLASS(oc);
    mc->desc = "Espressif ESP32-C3 machine";
    mc->default_cpu_type = TYPE_ESP_RISCV_CPU;
    object_class_property_add_bool(oc,"default-peripherals",esp32c3_defaults_get,esp32c3_defaults_set);
    object_class_property_add_bool(oc, "supermini-buttons",
                                   supermini_buttons_get, supermini_buttons_set);
    object_class_property_set_description(oc, "supermini-buttons",
        "Six active-low switches on GPIO 0/1/3/4/5/20 (modular boards only)");
    object_class_property_add_str(oc, "flash-model", esp32c3_flash_model_get,
                                  esp32c3_flash_model_set);
    object_class_property_set_description(oc, "flash-model",
        "Flash family: auto (legacy mapping), gd25q or w25q");
    object_class_property_add_str(oc, "flash-size", esp32c3_flash_size_get,
                                  esp32c3_flash_size_set);
    object_class_property_set_description(oc, "flash-size",
        "Flash capacity: auto (image size), 2M, 4M, 8M or 16M; image must match");
    mc->init = esp32c3_machine_init;
    mc->max_cpus = 1;
    mc->default_cpus = 1;
    mc->default_nic = TYPE_ESP32C3_WIFI;
    machine_add_audiodev_property(mc);
    // 0x4f600
    mc->default_ram_size = 400 * 1024;
}

/* Create a new type of machine ("child class") */
static const TypeInfo esp32c3_info = {
    .name = TYPE_ESP32C3_MACHINE,
    /* Specify the parent class, i.e. the class we derivate from */
    .parent = TYPE_MACHINE,
    /* Real size in bytes of our machine instance */
    .instance_size = sizeof(Esp32C3MachineState),
    /* Override the init function to one we defined above */
    .class_init = esp32c3_machine_class_init,
    .instance_init = esp32c3_instance_init,
};

static void esp32c3_machine_type_init(void)
{
    type_register_static(&esp32c3_info);
}

type_init(esp32c3_machine_type_init);
