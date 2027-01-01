/*
 * ESP8266 SAR-region ROM observation and opt-in internal-I2C approximation.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The retained ROM's SelectSpiFunction writes zero to 0x60000d48. Public
 * headers do not define this register. Strict mode rejects all accesses;
 * an explicit experimental option admits that observed write shape.
 * With BOTH allow-rom-clear and clock-approx, the SDK restart's bit1 pulse
 * and phy_get_bb_evm's bit0 pulse are readback latches: OUR APPROXIMATION,
 * not verified analog reset or capture behavior. They do not reset the CPU,
 * create PLL/EVM-ready status or erase analog state. Later PHY data/config
 * accesses remain separate; no EVM measurement is synthesized here.
 *
 * ROM 0x40007268/0x400072d8 establishes the command packing and busy bit.
 * The byte storage, zero reset values, independent hosts, 1 us completion,
 * reset cancellation and 0x60000d40 profile latch are OUR APPROXIMATION, not
 * verified silicon behavior. No PLL lock, RF calibration or analog signal
 * is synthesized. See docs/ESP8266_ANALOG_I2C.md for the exact evidence.
 *
 * rf-i2c-host1-approx independently opts into ROM host_id 1 (0x60000d04)
 * when clock-approx is also selected. The actual SDK chip_v6_rf_init writes
 * block 0x62/register 0; rf_i2c_init and rom_rfpll_reset additionally use
 * registers 4, 10 and 11 on this host/block. That option alone admits only
 * those four byte fields. Byte storage, zero reset and 1 us completion reuse
 * OUR SOFTWARE APPROXIMATION, not a measured PLL state or analog specification.
 * No lock/calibration result, ready bit, clock/IRQ/power/RF effect is created.
 * In particular rom_write_rfpll_sdm uses block 0x63/host 0, not this bank.
 * Host1 has separate state; the old hosts[] still represent ROM IDs 0/2/4.
 *
 * rf-i2c-channel-approx is separately default-off and also requires the old
 * clock/host1 options. SDK chip_60_set_channel writes host1/block0x62/reg1.
 * ROM and SDK rom_write_rfpll_sdm instead use host0/block0x63: reg0=7,
 * three caller bytes in regs3/4/5, then reg0=23. These banks are NOT aliases.
 * OUR APPROXIMATION: byte storage/readback and zero reset only. Host0 keeps
 * one command/timer/busy owner across blocks0x77/0x63, with separate backing.
 * Reg0 writes admit only the two observed values. No PLL frequency/lock,
 * calibration, ready/IRQ/clock/reset effect is created. In particular the
 * SDK's later host1 register5/7 reads remain unsupported, not synthetic
 * calibration results. A completion here is only the modeled bus transfer.
 * A bounded wrapped-SDK trace on a real ESP8266 records these targets and
 * the SDM callback sequence, but no host1 reg1 or SDM-field readbacks. It
 * does not verify our mirroring, reset or latency policy. Direct ROM calls
 * and quota-dropped operations are outside that observation's coverage.
 *
 * rf-i2c-pll-reset-approx independently admits ONLY the SDK/mask-ROM
 * rom_rfpll_reset write of 0xf3 to host0/block0x63/register1, with the old
 * clock/host1/channel prerequisites still required. These are software
 * sequence labels, not verified physical field or reset definitions.
 * OUR APPROXIMATION: use the existing single host0 bus timer/completion and
 * store the opaque written byte. No register1 readback is admitted, and no
 * other RFPLL/SDM field, ready/calibration/clock/IRQ/CPU state is changed.
 * The previous board trace did not cover this tuple. Bus completion, byte
 * storage and reset cancellation remain unmeasured silicon assumptions.
 */

#include "qemu/osdep.h"
#include "hw/misc/esp8266_sar.h"
#include "hw/qdev-properties.h"
#include "migration/vmstate.h"
#include "qemu/bitops.h"
#include "qemu/log.h"
#include "qemu/module.h"

#define I2C_WRITE BIT(24)
#define I2C_BUSY BIT(25)
#define I2C_TRANSFER_NS 1000
#define I2C_ROM_HOST1_OFFSET 4
#define I2C_SDK_RFPLL_BLOCK 0x62
#define I2C_SDK_SDM_BLOCK 0x63
#define I2C_SDK_CHANNEL_REGISTER 1
#define I2C_SDK_SDM_CONTROL_REGISTER 0
/* Observed software-sequence values; physical bit meanings are unqualified. */
#define I2C_SDK_SDM_BEGIN 7
#define I2C_SDK_SDM_END 23
/* Exact argument in both ESP8266 reset bodies; bit meanings are unknown. */
#define I2C_SDK_RFPLL_RESET_REGISTER 1
#define I2C_SDK_RFPLL_RESET_SEQUENCE_BYTE 0xf3
/* SDK sequence labels, not verified PLL source/lock bit definitions. */
#define SAR_PROFILE_BOOTSTRAP 0
#define SAR_PROFILE_SDK_BBPLL_BEGIN 8
#define SAR_PROFILE_SDK_BBPLL_END 4
#define SAR_SDK_BB_EVM_PULSE BIT(0)
#define SAR_RESET_SDK_PULSE BIT(1)
#define SAR_SDK_CONTROL_MASK (SAR_SDK_BB_EVM_PULSE | SAR_RESET_SDK_PULSE)

static bool esp8266_channel_enabled(Esp8266SarState *s)
{
    return s->rf_i2c_channel_approx && s->rf_i2c_host1_approx;
}

static bool esp8266_analog_register(Esp8266SarState *s, unsigned host,
                                    uint32_t command)
{
    unsigned block = command & 0xff;
    unsigned reg = (command >> 8) & 0xff;

    if (esp8266_channel_enabled(s) && host == 0 && block == I2C_SDK_SDM_BLOCK) {
        if (reg == I2C_SDK_RFPLL_RESET_REGISTER) {
            return s->rf_i2c_pll_reset_approx && (command & I2C_WRITE) &&
                   extract32(command, 16, 8) == I2C_SDK_RFPLL_RESET_SEQUENCE_BYTE;
        }
        return reg == I2C_SDK_SDM_CONTROL_REGISTER ||
               reg == 3 || reg == 4 || reg == 5;
    }

    /* Only the block/register pairs reviewed in change_bbpll160_sleep. */
    switch (host) {
    case 0: /* ROM host_id 0. */
        return block == 0x77 && (reg == 15 || reg == 24 || reg == 28);
    case 1: /* ROM host_id 2. */
        return block == 0x6a && reg == 8;
    case 2: /* ROM host_id 4. */
        return block == 0x67 && (reg == 1 || reg == 2 || reg == 4);
    default:
        return false;
    }
}

static Esp8266AnalogHost *esp8266_analog_host(Esp8266SarState *s,
                                             hwaddr address, unsigned size)
{
    if (!s->clock_approx || size != 4) {
        return NULL;
    }
    if (address % 8 == 0 && address / 8 < ARRAY_SIZE(s->hosts)) {
        return &s->hosts[address / 8];
    }
    if (s->rf_i2c_host1_approx && address == I2C_ROM_HOST1_OFFSET) {
        return &s->rf_host1;
    }
    return NULL;
}

static bool esp8266_analog_rf_host1_register(Esp8266SarState *s,
                                           uint32_t command)
{
    unsigned block = command & 0xff;
    unsigned reg = (command >> 8) & 0xff;

    /* SDK-observed control-byte accesses; physical field meanings unknown. */
    return block == I2C_SDK_RFPLL_BLOCK &&
           (reg == 0 || reg == 4 || reg == 10 || reg == 11 ||
            (esp8266_channel_enabled(s) && reg == I2C_SDK_CHANNEL_REGISTER));
}

static void esp8266_analog_complete(void *opaque)
{
    Esp8266AnalogHost *h = opaque;
    unsigned reg = (h->command >> 8) & 0xff;
    uint8_t *storage = h->registers;

    if (h == &h->sar->hosts[0] && (h->command & 0xff) == I2C_SDK_SDM_BLOCK) {
        storage = h->sar->rf_sdm_registers;
    }

    if (h->command & I2C_WRITE) {
        storage[reg] = h->command >> 16;
    } else {
        h->command |= (uint32_t)storage[reg] << 16;
    }
    h->command &= ~I2C_BUSY;
    if (h->sar->i2c_completions != UINT32_MAX) {
        h->sar->i2c_completions++;
    }
    if (h == &h->sar->rf_host1 && h->sar->model_host1_completions != UINT32_MAX) {
        h->sar->model_host1_completions++;
    }
    qemu_log_mask(LOG_UNIMP, "esp8266.sar: approximate I2C complete 0x%x\n",
                  h->command);
}

static MemTxResult esp8266_analog_read(void *opaque, hwaddr address,
                                     uint64_t *value, unsigned size,
                                     MemTxAttrs attrs)
{
    Esp8266SarState *s = opaque;
    Esp8266AnalogHost *h = esp8266_analog_host(s, address, size);

    *value = 0;
    if (!h) {
        return MEMTX_ERROR;
    }
    *value = h->command;
    return MEMTX_OK;
}

static MemTxResult esp8266_analog_write(void *opaque, hwaddr address,
                                      uint64_t value, unsigned size,
                                      MemTxAttrs attrs)
{
    Esp8266SarState *s = opaque;
    Esp8266AnalogHost *h = esp8266_analog_host(s, address, size);

    if (!h ||
        value & ~0x01ffffffU ||
        (!(value & I2C_WRITE) && (value & 0x00ff0000U)) ||
        !(h == &s->rf_host1 ? esp8266_analog_rf_host1_register(s, value) :
                             esp8266_analog_register(s, address / 8, value))) {
        return MEMTX_ERROR;
    }
    if (h == &s->hosts[0] && (value & 0xffff) == I2C_SDK_SDM_BLOCK &&
        (value & I2C_WRITE)) {
        uint8_t data = value >> 16;

        if (data != I2C_SDK_SDM_BEGIN && data != I2C_SDK_SDM_END) {
            return MEMTX_ERROR;
        }
    }
    /* Our policy: no queuing or replacement while this host is busy. */
    if (h->command & I2C_BUSY) {
        return MEMTX_ERROR;
    }
    h->command = value | I2C_BUSY;
    timer_mod_ns(h->timer, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) +
                           I2C_TRANSFER_NS);
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_analog_ops = {
    .read_with_attrs = esp8266_analog_read,
    .write_with_attrs = esp8266_analog_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static MemTxResult esp8266_sar_clock_read(void *opaque, hwaddr address,
                                        uint64_t *value, unsigned size,
                                        MemTxAttrs attrs)
{
    Esp8266SarState *s = opaque;

    *value = 0;
    if (!s->clock_approx) {
        return MEMTX_ERROR;
    }
    *value = s->clock_profile;
    return MEMTX_OK;
}

static MemTxResult esp8266_sar_clock_write(void *opaque, hwaddr address,
                                         uint64_t value, unsigned size,
                                         MemTxAttrs attrs)
{
    Esp8266SarState *s = opaque;

    /*
     * rtc_init_clk selects 8; bbpll_cal selects 8, waits, then selects 4
     * using (word & ~0x0c) | profile. OUR APPROXIMATION is readback only:
     * no PLL-lock event, analog calibration result or CPU clock change.
     */
    if (!s->clock_approx ||
        (value != SAR_PROFILE_BOOTSTRAP &&
         value != SAR_PROFILE_SDK_BBPLL_BEGIN &&
         value != SAR_PROFILE_SDK_BBPLL_END)) {
        return MEMTX_ERROR;
    }
    s->clock_profile = value;
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_sar_clock_ops = {
    .read_with_attrs = esp8266_sar_clock_read,
    .write_with_attrs = esp8266_sar_clock_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static MemTxResult esp8266_sar_read(void *opaque, hwaddr address,
                                  uint64_t *value, unsigned size,
                                  MemTxAttrs attrs)
{
    Esp8266SarState *s = opaque;

    *value = 0;
    if (s->allow_rom_clear && s->clock_approx) {
        *value = s->reset_control;
        return MEMTX_OK;
    }
    return MEMTX_ERROR;
}

static MemTxResult esp8266_sar_write(void *opaque, hwaddr address,
                                   uint64_t value, unsigned size,
                                   MemTxAttrs attrs)
{
    Esp8266SarState *s = opaque;

    /*
     * Observed SDK phy_get_bb_evm sets bit0 and then clears only that bit.
     * Our opt-in latch preserves bit1 across that sequence, without claiming
     * what either pulse does to silicon or supplying a PHY capture result.
     */
    if (!s->allow_rom_clear ||
        (value != 0 && (!s->clock_approx ||
                       (value & ~(uint64_t)SAR_SDK_CONTROL_MASK)))) {
        return MEMTX_ERROR;
    }
    s->reset_control = value;
    if (value == 0 && s->observed_clears != UINT32_MAX) {
        s->observed_clears++;
    }
    qemu_log_mask(LOG_UNIMP,
                  "esp8266.sar: experimental reset-control write 0x%x\n",
                  (unsigned)value);
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_sar_ops = {
    .read_with_attrs = esp8266_sar_read,
    .write_with_attrs = esp8266_sar_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_sar_reset(DeviceState *dev)
{
    Esp8266SarState *s = ESP8266_SAR(dev);

    s->observed_clears = 0;
    s->reset_control = 0;
    s->clock_profile = SAR_PROFILE_BOOTSTRAP;
    s->i2c_completions = 0;
    s->model_host1_completions = 0;
    for (int i = 0; i < ARRAY_SIZE(s->hosts); i++) {
        timer_del(s->hosts[i].timer);
        s->hosts[i].command = 0;
        memset(s->hosts[i].registers, 0, sizeof(s->hosts[i].registers));
    }
    timer_del(s->rf_host1.timer);
    s->rf_host1.command = 0;
    memset(s->rf_host1.registers, 0, sizeof(s->rf_host1.registers));
    memset(s->rf_sdm_registers, 0, sizeof(s->rf_sdm_registers));
}

static void esp8266_sar_init(Object *obj)
{
    Esp8266SarState *s = ESP8266_SAR(obj);

    memory_region_init_io(&s->mmio, obj, &esp8266_sar_ops, s,
                          TYPE_ESP8266_SAR, 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->mmio);
    memory_region_init_io(&s->i2c_mmio, obj, &esp8266_analog_ops, s,
                          "esp8266.internal-i2c", 0x14);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->i2c_mmio);
    memory_region_init_io(&s->clock_mmio, obj, &esp8266_sar_clock_ops, s,
                          "esp8266.sar-clock", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->clock_mmio);
    for (int i = 0; i < ARRAY_SIZE(s->hosts); i++) {
        s->hosts[i].sar = s;
        s->hosts[i].timer = timer_new_ns(QEMU_CLOCK_VIRTUAL,
                                        esp8266_analog_complete, &s->hosts[i]);
    }
    s->rf_host1.sar = s;
    s->rf_host1.timer = timer_new_ns(QEMU_CLOCK_VIRTUAL,
                                    esp8266_analog_complete, &s->rf_host1);
    object_property_add_uint32_ptr(obj, "observed-clears", &s->observed_clears,
                                   OBJ_PROP_FLAG_READ);
    object_property_add_uint32_ptr(obj, "clock-profile", &s->clock_profile,
                                   OBJ_PROP_FLAG_READ);
    object_property_add_uint32_ptr(obj, "i2c-completions", &s->i2c_completions,
                                   OBJ_PROP_FLAG_READ);
    /* Read-only model diagnostic, not a hardware register or calibration bit. */
    object_property_add_uint32_ptr(obj, "model-host1-completions",
                                   &s->model_host1_completions, OBJ_PROP_FLAG_READ);
}

static void esp8266_sar_finalize(Object *obj)
{
    Esp8266SarState *s = ESP8266_SAR(obj);

    for (int i = 0; i < ARRAY_SIZE(s->hosts); i++) {
        timer_free(s->hosts[i].timer);
    }
    timer_free(s->rf_host1.timer);
}

static const Property esp8266_sar_properties[] = {
    DEFINE_PROP_BOOL("allow-rom-clear", Esp8266SarState,
                     allow_rom_clear, false),
    DEFINE_PROP_BOOL("clock-approx", Esp8266SarState, clock_approx, false),
    DEFINE_PROP_BOOL("rf-i2c-host1-approx", Esp8266SarState,
                     rf_i2c_host1_approx, false),
    DEFINE_PROP_BOOL("rf-i2c-channel-approx", Esp8266SarState,
                     rf_i2c_channel_approx, false),
    DEFINE_PROP_BOOL("rf-i2c-pll-reset-approx", Esp8266SarState,
                     rf_i2c_pll_reset_approx, false),
    DEFINE_PROP_END_OF_LIST(),
};

static const VMStateDescription esp8266_sar_vmstate = {
    .name = TYPE_ESP8266_SAR,
    .unmigratable = true,
};

static void esp8266_sar_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, esp8266_sar_reset);
    device_class_set_props(dc, esp8266_sar_properties);
    dc->vmsd = &esp8266_sar_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_sar_type = {
    .name = TYPE_ESP8266_SAR,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266SarState),
    .instance_init = esp8266_sar_init,
    .instance_finalize = esp8266_sar_finalize,
    .class_init = esp8266_sar_class_init,
};

static void esp8266_sar_register_types(void)
{
    type_register_static(&esp8266_sar_type);
}

type_init(esp8266_sar_register_types)
