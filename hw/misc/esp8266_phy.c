/*
 * ESP8266 SDK PHY configuration and optional synthetic BB sample input.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The supplied v3.4 SDK phy_reg_default() selects these two encodings using
 * eFuse word2 bits13/15. Individual bit meanings remain unqualified.
 *
 * OUR APPROXIMATION: phy_get_bb_evm() reads 0x60009800 and returns bits28:16.
 * The optional sdk-bb-sample is a static external input with unknown physical
 * meaning, not a calibrated EVM/RF measurement or a hardware reset value.
 * No ready/valid indication, capture timing or SAR-pulse coupling is modeled.
 * The input is configuration, persists through reset and is rejected by
 * default. All other bits read as zero by model policy only.
 *
 * The separate ant-init-approx profile admits only the three source-bound
 * tail writes in SDK ant_switch_init(). OUR APPROXIMATION: reset-zero readback
 * latches, not antenna/RF behavior, CCA status, readiness or timing. The SDK
 * sets bit23 at 0x60009b00; this is not the separately discussed CCA bit28.
 * Optional 0x60009d60/64 table-writing branches remain unsupported.
 *
 * rf-init-word-approx is another independent, default-off software profile.
 * OUR APPROXIMATION: 0x600005e8 is a latch initialized from explicit startup
 * input sdk-rf-init-word (default model value 0, not a silicon reset claim).
 * Writes admit only idempotence and the three SDK read/modify/write shapes,
 * preserving all other input bits. A loader snapshot has nonzero fields;
 * it is not an active-SDK/cold-reset specification and is not hardcoded here.
 * Field, power/clock and RF calibration semantics remain unestablished.
 *
 * pbus-word-approx is independent and default-off. OUR APPROXIMATION:
 * 0x600005a0 is an input-seeded software latch, not a PBUS engine. The v3.4
 * chip_v6_rf_init instructions at 0x402581c2..0x402581d3 perform exactly
 * (word & 0xe0ffffff) | 0x1c000000. Accept only that RMW and idempotence.
 * ROM rom_pbus_force_test (0x4000747c) polls this word's bit31 after writing
 * 0x60000594. The RMW preserves bit31; this model NEVER clears it to invent
 * completion. The optional control-word subset below is not a command engine;
 * packed PBUS transfers and data 0x600005a4 remain unsupported.
 * Local post-start/wait samples support the SDK field, not cold-reset values
 * or operation timing. Explicit startup input (model default 0) is restored
 * on reset by model policy. No RF, ready, IRQ, clock or reset side effects.
 * Similar ESP32/S3 ROM loops use other addresses; see docs/ROM_COMPARISON.md.
 *
 * rf-init-field-approx independently admits the next SDK RMW at 0x60000598.
 * OUR APPROXIMATION: input-seeded software readback, not a hardware field
 * implementation. In the diagnostic ELF, chip_v6_rf_init at 0x402581de..ef
 * performs (word & 0xcfffffff) | 0x10000000: bits29:28 become 1; all other
 * bits remain unchanged. No direct 0x60000598 binding was found in the reviewed
 * ROM literal/offset candidates. Adjacent ROM PBUS command/status accesses
 * do not establish this word's field meanings, reset value or side effects.
 * Reset restores the configured synthetic input (model default 0). The latch
 * has no coupling to PBUS completion, RF calibration, IRQs, clocks or reset.
 *
 * mac-phy-control-approx is a separate, default-off software contract at
 * 0x3ff20c70. OUR APPROXIMATION: configured-input readback and the SDK's
 * read/clear-bit1/write at diagnostic ELF 0x402581f4..0x402581fe. ROM
 * rom_pbus_debugmode reads this word at 0x4000739e and tests bit1; this does
 * not establish power-on state or hardware RF handshaking. teatime-os calls
 * the word MAC_PHY_CTRL, but its RF_UP name is not a silicon specification.
 * Accept idempotence/bit1 clearing only, preserve other bits, and restore the
 * declared input on reset. No RF-ready, PBUS completion, IRQ, clock, TSF or
 * CPU-reset side effect is invented; guest bit1 setting remains unsupported.
 *
 * pbus-control-approx independently enables a software mode-bit subset at
 * 0x60000594. OUR APPROXIMATION: readback plus the SDK's bit0 set/clear only,
 * preserving every other declared input bit; reset restores that input.
 * In the retained ordinary SDK ELF ram_pbus_debugmode reads at 0x40256d61,
 * ORs bit0 at 0x40256d8d and stores at 0x40256d93. Its companion RMW sets
 * bit27 at 0x60009b08; rom_pbus_workmode clears both bits. The latter word
 * still needs ant-init-approx, and gains only those preserving RMWs when
 * BOTH options are enabled. Community debug/sleep names do not establish
 * radio or power effects. No automatic coupling exists between the latches.
 * Force-test bit1/payload writes, busy/ready transitions, packed PBUS data,
 * calibration, IRQs and clock/reset effects remain unimplemented.
 */

#include "qemu/osdep.h"
#include "hw/misc/esp8266_phy.h"
#include "hw/qdev-properties.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "qemu/log.h"
#include "qemu/module.h"

#define SDK_PHY_DEFAULT 0xeab4d027U
#define SDK_PHY_TYPE2_EXTRA_PADS 0xe690a568U
#define SDK_BB_SAMPLE_MASK 0x1fffU
#define SDK_BB_SAMPLE_SHIFT 16
/* Software-sequence aliases; physical field meanings are unestablished. */
#define SDK_ANT_SET_WORD BIT(23)
#define SDK_ANT_FIELD_WORD 0x800U
#define SDK_ANT_SELECT_WORD 2U
#define SDK_RF_INIT_WORD_BIT23 BIT(23)
#define SDK_RF_INIT_WORD_CLEAR23_24 0xfe7fffffU
#define SDK_RF_INIT_WORD_CLEAR27 0xf7ffffffU
/* Names describe the verified SDK sequence, not physical field meanings. */
#define SDK_PBUS_WORD_KEEP 0xe0ffffffU
#define SDK_PBUS_WORD_FIELD 0x1c000000U
#define SDK_RF_INIT_FIELD_KEEP 0xcfffffffU
#define SDK_RF_INIT_FIELD_VALUE BIT(28)
#define SDK_MAC_PHY_CONTROL_BIT1 BIT(1)
#define SDK_PBUS_CONTROL_MODE_BIT0 BIT(0)
#define SDK_PBUS_BB_COMPANION_BIT27 BIT(27)
#define SDK_PBUS_BB_COMPANION_INDEX 1

static MemTxResult esp8266_phy_pbus_control_read(void *opaque, hwaddr address,
                                               uint64_t *value, unsigned size,
                                               MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;

    *value = 0;
    if (!s->pbus_control_approx || address != 0 || size != 4) {
        return MEMTX_ERROR;
    }
    *value = s->sdk_pbus_control;
    return MEMTX_OK;
}

static MemTxResult esp8266_phy_pbus_control_write(void *opaque, hwaddr address,
                                                uint64_t value, unsigned size,
                                                MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;
    uint32_t previous = s->sdk_pbus_control;

    if (!s->pbus_control_approx || address != 0 || size != 4 ||
        (value != previous &&
         value != (previous | SDK_PBUS_CONTROL_MODE_BIT0) &&
         value != (previous & ~SDK_PBUS_CONTROL_MODE_BIT0))) {
        return MEMTX_ERROR;
    }
    s->sdk_pbus_control = value;
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_phy_pbus_control_ops = {
    .read_with_attrs = esp8266_phy_pbus_control_read,
    .write_with_attrs = esp8266_phy_pbus_control_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static MemTxResult esp8266_phy_mac_control_read(void *opaque, hwaddr address,
                                              uint64_t *value, unsigned size,
                                              MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;

    *value = 0;
    if (!s->mac_phy_control_approx || address != 0 || size != 4) {
        return MEMTX_ERROR;
    }
    *value = s->sdk_mac_phy_control;
    return MEMTX_OK;
}

static MemTxResult esp8266_phy_mac_control_write(void *opaque, hwaddr address,
                                               uint64_t value, unsigned size,
                                               MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;
    uint32_t previous = s->sdk_mac_phy_control;

    if (!s->mac_phy_control_approx || address != 0 || size != 4 ||
        (value != previous &&
         value != (previous & ~SDK_MAC_PHY_CONTROL_BIT1))) {
        return MEMTX_ERROR;
    }
    s->sdk_mac_phy_control = value;
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_phy_mac_control_ops = {
    .read_with_attrs = esp8266_phy_mac_control_read,
    .write_with_attrs = esp8266_phy_mac_control_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static MemTxResult esp8266_phy_rf_field_read(void *opaque, hwaddr address,
                                           uint64_t *value, unsigned size,
                                           MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;

    *value = 0;
    if (!s->rf_init_field_approx || address != 0 || size != 4) {
        return MEMTX_ERROR;
    }
    *value = s->sdk_rf_init_field_word;
    return MEMTX_OK;
}

static MemTxResult esp8266_phy_rf_field_write(void *opaque, hwaddr address,
                                            uint64_t value, unsigned size,
                                            MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;
    uint32_t previous = s->sdk_rf_init_field_word;

    if (!s->rf_init_field_approx || address != 0 || size != 4 ||
        (value != previous &&
         value != ((previous & SDK_RF_INIT_FIELD_KEEP) |
                   SDK_RF_INIT_FIELD_VALUE))) {
        return MEMTX_ERROR;
    }
    s->sdk_rf_init_field_word = value;
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_phy_rf_field_ops = {
    .read_with_attrs = esp8266_phy_rf_field_read,
    .write_with_attrs = esp8266_phy_rf_field_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static MemTxResult esp8266_phy_pbus_word_read(void *opaque, hwaddr address,
                                            uint64_t *value, unsigned size,
                                            MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;

    *value = 0;
    if (!s->pbus_word_approx || address != 0 || size != 4) {
        return MEMTX_ERROR;
    }
    *value = s->sdk_pbus_word;
    return MEMTX_OK;
}

static MemTxResult esp8266_phy_pbus_word_write(void *opaque, hwaddr address,
                                             uint64_t value, unsigned size,
                                             MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;
    uint32_t previous = s->sdk_pbus_word;

    if (!s->pbus_word_approx || address != 0 || size != 4 ||
        (value != previous &&
         value != ((previous & SDK_PBUS_WORD_KEEP) | SDK_PBUS_WORD_FIELD))) {
        return MEMTX_ERROR;
    }
    s->sdk_pbus_word = value;
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_phy_pbus_word_ops = {
    .read_with_attrs = esp8266_phy_pbus_word_read,
    .write_with_attrs = esp8266_phy_pbus_word_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static MemTxResult esp8266_phy_rf_word_read(void *opaque, hwaddr address,
                                          uint64_t *value, unsigned size,
                                          MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;

    *value = 0;
    if (!s->rf_init_word_approx || address != 0 || size != 4) {
        return MEMTX_ERROR;
    }
    *value = s->sdk_rf_init_word;
    return MEMTX_OK;
}

static MemTxResult esp8266_phy_rf_word_write(void *opaque, hwaddr address,
                                           uint64_t value, unsigned size,
                                           MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;
    uint32_t previous = s->sdk_rf_init_word;

    if (!s->rf_init_word_approx || address != 0 || size != 4 ||
        (value != previous &&
         value != (previous & SDK_RF_INIT_WORD_CLEAR23_24) &&
         value != (previous & SDK_RF_INIT_WORD_CLEAR27) &&
         value != ((previous & SDK_RF_INIT_WORD_CLEAR23_24) |
                   SDK_RF_INIT_WORD_BIT23))) {
        return MEMTX_ERROR;
    }
    s->sdk_rf_init_word = value;
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_phy_rf_word_ops = {
    .read_with_attrs = esp8266_phy_rf_word_read,
    .write_with_attrs = esp8266_phy_rf_word_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static MemTxResult esp8266_phy_ant_read(void *opaque, hwaddr address,
                                      uint64_t *value, unsigned size,
                                      MemTxAttrs attrs)
{
    Esp8266PhyAntWord *word = opaque;

    *value = 0;
    if (!word->owner->ant_init_approx || address != 0 || size != 4) {
        return MEMTX_ERROR;
    }
    *value = word->value;
    return MEMTX_OK;
}

static MemTxResult esp8266_phy_ant_write(void *opaque, hwaddr address,
                                       uint64_t value, unsigned size,
                                       MemTxAttrs attrs)
{
    Esp8266PhyAntWord *word = opaque;
    Esp8266PhyConfigState *s = word->owner;
    bool pbus_companion = s->pbus_control_approx &&
        word == &s->ant_words[SDK_PBUS_BB_COMPANION_INDEX];

    if (!s->ant_init_approx || address != 0 || size != 4 ||
        (value != word->accepted &&
         !(pbus_companion &&
           (value == (word->value | SDK_PBUS_BB_COMPANION_BIT27) ||
            value == (word->value & ~SDK_PBUS_BB_COMPANION_BIT27))))) {
        return MEMTX_ERROR;
    }
    word->value = value;
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_phy_ant_ops = {
    .read_with_attrs = esp8266_phy_ant_read,
    .write_with_attrs = esp8266_phy_ant_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static MemTxResult esp8266_phy_sample_read(void *opaque, hwaddr address,
                                         uint64_t *value, unsigned size,
                                         MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;

    *value = 0;
    if (!s->bb_sample_approx || address != 0 || size != 4) {
        return MEMTX_ERROR;
    }
    *value = (uint64_t)s->sdk_bb_sample << SDK_BB_SAMPLE_SHIFT;
    return MEMTX_OK;
}

static MemTxResult esp8266_phy_sample_write(void *opaque, hwaddr address,
                                          uint64_t value, unsigned size,
                                          MemTxAttrs attrs)
{
    /* A guest write cannot change the configured external input. */
    return MEMTX_ERROR;
}

static const MemoryRegionOps esp8266_phy_sample_ops = {
    .read_with_attrs = esp8266_phy_sample_read,
    .write_with_attrs = esp8266_phy_sample_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static uint64_t esp8266_phy_read(void *opaque, hwaddr address, unsigned size)
{
    return ESP8266_PHY_CONFIG(opaque)->config;
}

static MemTxResult esp8266_phy_write(void *opaque, hwaddr address,
                                   uint64_t value, unsigned size,
                                   MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;

    if (value != SDK_PHY_DEFAULT && value != SDK_PHY_TYPE2_EXTRA_PADS) {
        qemu_log_mask(LOG_UNIMP, "esp8266.phy: unknown configuration word\n");
        return MEMTX_ERROR;
    }
    s->config = value;
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_phy_ops = {
    .read = esp8266_phy_read,
    .write_with_attrs = esp8266_phy_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_phy_reset(DeviceState *dev)
{
    Esp8266PhyConfigState *s = ESP8266_PHY_CONFIG(dev);

    /* Deterministic model policy; a physical cold value is not established. */
    s->config = 0;
    s->sdk_rf_init_word = s->sdk_rf_init_initial_word;
    s->sdk_pbus_word = s->sdk_pbus_initial_word;
    s->sdk_rf_init_field_word = s->sdk_rf_init_field_initial_word;
    s->sdk_mac_phy_control = s->sdk_mac_phy_control_initial;
    s->sdk_pbus_control = s->sdk_pbus_control_initial;
    for (unsigned i = 0; i < ARRAY_SIZE(s->ant_words); i++) {
        s->ant_words[i].value = 0;
    }
}

static void esp8266_phy_realize(DeviceState *dev, Error **errp)
{
    Esp8266PhyConfigState *s = ESP8266_PHY_CONFIG(dev);

    if (s->sdk_bb_sample & ~SDK_BB_SAMPLE_MASK) {
        error_setg(errp, "esp8266.phy-config: sdk-bb-sample must fit 13 bits");
        return;
    }
    /* Default mode retains the previously unmapped guest access. */
    s->sdk_rf_init_word = s->sdk_rf_init_initial_word;
    memory_region_set_enabled(&s->sdk_bb_sample_mmio, s->bb_sample_approx);
    memory_region_set_enabled(&s->sdk_rf_init_word_mmio,
                              s->rf_init_word_approx);
    s->sdk_pbus_word = s->sdk_pbus_initial_word;
    memory_region_set_enabled(&s->sdk_pbus_word_mmio, s->pbus_word_approx);
    s->sdk_rf_init_field_word = s->sdk_rf_init_field_initial_word;
    memory_region_set_enabled(&s->sdk_rf_init_field_mmio,
                              s->rf_init_field_approx);
    s->sdk_mac_phy_control = s->sdk_mac_phy_control_initial;
    memory_region_set_enabled(&s->mac_phy_control_mmio,
                              s->mac_phy_control_approx);
    s->sdk_pbus_control = s->sdk_pbus_control_initial;
    memory_region_set_enabled(&s->pbus_control_mmio, s->pbus_control_approx);
    for (unsigned i = 0; i < ARRAY_SIZE(s->ant_words); i++) {
        memory_region_set_enabled(&s->ant_words[i].mmio, s->ant_init_approx);
    }
}

static void esp8266_phy_init(Object *obj)
{
    Esp8266PhyConfigState *s = ESP8266_PHY_CONFIG(obj);
    static const uint32_t accepted[ESP8266_PHY_ANT_WORDS] = {
        SDK_ANT_SET_WORD, SDK_ANT_FIELD_WORD, SDK_ANT_SELECT_WORD,
    };

    memory_region_init_io(&s->mmio, obj, &esp8266_phy_ops, s,
                          TYPE_ESP8266_PHY_CONFIG, 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->mmio);
    memory_region_init_io(&s->sdk_bb_sample_mmio, obj, &esp8266_phy_sample_ops,
                          s, TYPE_ESP8266_PHY_CONFIG ".sdk-bb-sample", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->sdk_bb_sample_mmio);
    for (unsigned i = 0; i < ARRAY_SIZE(s->ant_words); i++) {
        Esp8266PhyAntWord *word = &s->ant_words[i];
        g_autofree char *name = g_strdup_printf(
            TYPE_ESP8266_PHY_CONFIG ".sdk-ant-%u", i);

        word->owner = s;
        word->accepted = accepted[i];
        memory_region_init_io(&word->mmio, obj, &esp8266_phy_ant_ops,
                              word, name, 4);
        sysbus_init_mmio(SYS_BUS_DEVICE(obj), &word->mmio);
    }
    memory_region_init_io(&s->sdk_rf_init_word_mmio, obj,
                          &esp8266_phy_rf_word_ops, s,
                          TYPE_ESP8266_PHY_CONFIG ".sdk-rf-init-word", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->sdk_rf_init_word_mmio);
    memory_region_init_io(&s->sdk_pbus_word_mmio, obj,
                          &esp8266_phy_pbus_word_ops, s,
                          TYPE_ESP8266_PHY_CONFIG ".sdk-pbus-word", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->sdk_pbus_word_mmio);
    memory_region_init_io(&s->sdk_rf_init_field_mmio, obj,
                          &esp8266_phy_rf_field_ops, s,
                          TYPE_ESP8266_PHY_CONFIG ".sdk-rf-init-field-word", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->sdk_rf_init_field_mmio);
    memory_region_init_io(&s->mac_phy_control_mmio, obj,
                          &esp8266_phy_mac_control_ops, s,
                          TYPE_ESP8266_PHY_CONFIG ".sdk-mac-phy-control", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->mac_phy_control_mmio);
    memory_region_init_io(&s->pbus_control_mmio, obj,
                          &esp8266_phy_pbus_control_ops, s,
                          TYPE_ESP8266_PHY_CONFIG ".sdk-pbus-control", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->pbus_control_mmio);
}

static const Property esp8266_phy_properties[] = {
    DEFINE_PROP_BOOL("bb-sample-approx", Esp8266PhyConfigState,
                     bb_sample_approx, false),
    DEFINE_PROP_UINT32("sdk-bb-sample", Esp8266PhyConfigState,
                       sdk_bb_sample, 0),
    DEFINE_PROP_BOOL("ant-init-approx", Esp8266PhyConfigState,
                     ant_init_approx, false),
    DEFINE_PROP_BOOL("rf-init-word-approx", Esp8266PhyConfigState,
                     rf_init_word_approx, false),
    DEFINE_PROP_UINT32("sdk-rf-init-word", Esp8266PhyConfigState,
                       sdk_rf_init_initial_word, 0),
    DEFINE_PROP_BOOL("pbus-word-approx", Esp8266PhyConfigState,
                     pbus_word_approx, false),
    DEFINE_PROP_UINT32("sdk-pbus-word", Esp8266PhyConfigState,
                       sdk_pbus_initial_word, 0),
    DEFINE_PROP_BOOL("rf-init-field-approx", Esp8266PhyConfigState,
                     rf_init_field_approx, false),
    DEFINE_PROP_UINT32("sdk-rf-init-field-word", Esp8266PhyConfigState,
                       sdk_rf_init_field_initial_word, 0),
    DEFINE_PROP_BOOL("mac-phy-control-approx", Esp8266PhyConfigState,
                     mac_phy_control_approx, false),
    DEFINE_PROP_UINT32("sdk-mac-phy-control", Esp8266PhyConfigState,
                       sdk_mac_phy_control_initial, 0),
    DEFINE_PROP_BOOL("pbus-control-approx", Esp8266PhyConfigState,
                     pbus_control_approx, false),
    DEFINE_PROP_UINT32("sdk-pbus-control", Esp8266PhyConfigState,
                       sdk_pbus_control_initial, 0),
    DEFINE_PROP_END_OF_LIST(),
};

static const VMStateDescription esp8266_phy_vmstate = {
    .name = TYPE_ESP8266_PHY_CONFIG,
    .unmigratable = true,
};

static void esp8266_phy_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    device_class_set_legacy_reset(dc, esp8266_phy_reset);
    dc->realize = esp8266_phy_realize;
    device_class_set_props(dc, esp8266_phy_properties);
    dc->vmsd = &esp8266_phy_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_phy_type = {
    .name = TYPE_ESP8266_PHY_CONFIG,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266PhyConfigState),
    .instance_init = esp8266_phy_init,
    .class_init = esp8266_phy_class_init,
};

static void esp8266_phy_register_types(void)
{
    type_register_static(&esp8266_phy_type);
}

type_init(esp8266_phy_register_types)
