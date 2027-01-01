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
 * 0x60000594. The RMW preserves bit31; the software-word profile never clears
 * a supplied busy bit to invent completion. The separate transfer option
 * below requires an idle initial status and applies a functional transaction.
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
 * Without the transfer option, force-test writes/data remain unsupported.
 * Calibration, IRQs and clock/reset effects remain unimplemented in all modes.
 *
 * pbus-transfer-approx is a separate default-off FUNCTIONAL APPROXIMATION,
 * not analog/RF behavior. It requires the mode/status profiles, an idle
 * status seed, and a nonstrobed control seed without unqualified bit16.
 * The SDK/ROM pack reg<<2, data<<5, selector<<14 and strobe bit1; this subset
 * supports selectors 1..3 and nine-bit data only. A rising strobe applies
 * the selected field in the SDK's packed read window synchronously, with
 * zero modeled wire latency. The status busy bracket ends only after that
 * write; all other status bits, including ready bit30, are preserved.
 * Write-to-window mirroring is OUR SYNTHETIC REGISTER-FILE ASSUMPTION:
 * packing/extraction instructions alone do not prove physical mirroring.
 * Only mode1 packets are admitted, preserving bit0; mode0 packets reject.
 * The guest clears command bit1 explicitly; reads never clear it.
 * Five declared synthetic initial window words are not calibration inputs
 * measured on silicon. Reset restores them. No RF/ready state, analog
 * measurement, IRQ, timer, CPU-clock or power transition is fabricated.
 * Selector4 and other upper-field command encodings need separate evidence.
 *
 * dig-rx-control-approx independently enables two SDK-observed software words.
 * stop_dig_rx saves 0x60009a2c and clears bit19; start_dig_rx restores that
 * saved argument after setting then clearing bit0 at 0x60009b60. Both also
 * use the existing 0x60009b08 bit27 companion, whose old profile is unchanged.
 * OUR APPROXIMATION: configured-input readback with only bit19/bit0 writable,
 * respectively; reset restores the declared inputs, not silicon defaults.
 * The names describe SDK access order, not verified receiver enable/reset
 * semantics. No automatic coupling, RF reception, calibration, ready state,
 * sample generation, IRQ, timer, clock, CPU reset or power effect is modeled.
 * SDK start writes a saved full word; this subset supports restoring bit19
 * while rejecting changes to the unqualified surrounding fields.
 */

/*
 * rf-channel-control-approx separately admits the exact paired RMW in SDK
 * ram_set_channel_freq at 0x600005c8: OR bits20..23 before programming,
 * AND their complement afterward. A bounded ROM-loader board reference
 * observes set/clear readback and restoration of the original masked field;
 * it does not establish these bits' physical meaning in the running SDK.
 * OUR APPROXIMATION: software storage seeded by sdk-rf-channel-control,
 * restored to that configured input on reset. The zero model seed is not a
 * silicon reset value. No PLL, RF-ready, calibration, IRQ, clock, timer or
 * CPU-reset consequence is synthesized. Other fields in this word, including
 * the separate SDK sleep-path bits16..17, remain unimplemented for writes.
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
/* Exact SDK set/clear mask, not a verified hardware enable-bit definition. */
#define SDK_RF_CHANNEL_CONTROL_FIELD 0x00f00000U
#define SDK_PBUS_CONTROL_MODE_BIT0 BIT(0)
#define SDK_PBUS_BB_COMPANION_BIT27 BIT(27)
#define SDK_PBUS_BB_COMPANION_INDEX 1
#define SDK_PBUS_STROBE_BIT1 BIT(1)
#define SDK_PBUS_BUSY_BIT31 BIT(31)
#define SDK_PBUS_UNQUALIFIED_CONTROL_BIT16 BIT(16)
#define SDK_PBUS_PACKET_KEEP 0xffff0001U
#define SDK_PBUS_REGISTER_SHIFT 2
#define SDK_PBUS_REGISTER_MASK 7U
#define SDK_PBUS_DATA_SHIFT 5
#define SDK_PBUS_DATA_MASK 0x1ffU
#define SDK_PBUS_SELECTOR_SHIFT 14
#define SDK_PBUS_SELECTOR_MASK 3U
/* Source-sequence aliases, not physical enable/reset definitions. */
#define SDK_DIG_RX_CONTROL_BIT19 BIT(19)
#define SDK_DIG_RX_TOGGLE_BIT0 BIT(0)

static MemTxResult esp8266_phy_dig_rx_read(void *opaque, hwaddr address,
                                         uint64_t *value, unsigned size,
                                         MemTxAttrs attrs)
{
    Esp8266PhyRxWord *word = opaque;

    *value = 0;
    if (!word->owner->dig_rx_control_approx || address != 0 || size != 4) {
        return MEMTX_ERROR;
    }
    *value = word->value;
    return MEMTX_OK;
}

static MemTxResult esp8266_phy_dig_rx_write(void *opaque, hwaddr address,
                                          uint64_t value, unsigned size,
                                          MemTxAttrs attrs)
{
    Esp8266PhyRxWord *word = opaque;

    if (!word->owner->dig_rx_control_approx || address != 0 || size != 4 ||
        ((value ^ word->value) & ~(uint64_t)word->writable_mask)) {
        return MEMTX_ERROR;
    }
    word->value = value;
    qemu_log_mask(LOG_UNIMP, "esp8266.phy: approximate SDK dig-rx word write\n");
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_phy_dig_rx_ops = {
    .read_with_attrs = esp8266_phy_dig_rx_read,
    .write_with_attrs = esp8266_phy_dig_rx_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static MemTxResult esp8266_phy_pbus_transfer(Esp8266PhyConfigState *s,
                                           uint32_t command)
{
    /* ROM/SDK read-window selector bases, not physical reset values. */
    static const uint8_t bases[] = { 0, 2, 4, 5, 7, 9, 11, 12 };
    uint32_t previous = s->sdk_pbus_control;
    unsigned selector = (command >> SDK_PBUS_SELECTOR_SHIFT) &
                        SDK_PBUS_SELECTOR_MASK;
    unsigned reg = (command >> SDK_PBUS_REGISTER_SHIFT) & SDK_PBUS_REGISTER_MASK;
    unsigned index, word, shift;
    uint32_t mask, payload, status;

    if (!s->pbus_transfer_approx || !(command & SDK_PBUS_STROBE_BIT1) ||
        (previous & SDK_PBUS_STROBE_BIT1) || !selector ||
        !(command & SDK_PBUS_CONTROL_MODE_BIT0) ||
        ((command ^ previous) & SDK_PBUS_PACKET_KEEP) ||
        (s->sdk_pbus_word & SDK_PBUS_BUSY_BIT31)) {
        return MEMTX_ERROR;
    }
    index = bases[reg] + selector - 1;
    word = index / 3;
    shift = index == 12 ? 0 : 18 - 9 * (index % 3);
    if (word >= ARRAY_SIZE(s->sdk_pbus_data)) {
        return MEMTX_ERROR;
    }
    mask = SDK_PBUS_DATA_MASK << shift;
    payload = ((command >> SDK_PBUS_DATA_SHIFT) & SDK_PBUS_DATA_MASK) << shift;
    status = s->sdk_pbus_word;
    s->sdk_pbus_word = status | SDK_PBUS_BUSY_BIT31;
    s->sdk_pbus_data[word] = (s->sdk_pbus_data[word] & ~mask) | payload;
    s->sdk_pbus_control = command;
    s->model_pbus_transfer_count++;
    /* Synchronous functional completion after the target data actually changed. */
    s->sdk_pbus_word = status;
    return MEMTX_OK;
}

static MemTxResult esp8266_phy_pbus_data_read(void *opaque, hwaddr address,
                                            uint64_t *value, unsigned size,
                                            MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;

    *value = 0;
    if (!s->pbus_transfer_approx || size != 4 || (address & 3) ||
        address / 4 >= ARRAY_SIZE(s->sdk_pbus_data)) {
        return MEMTX_ERROR;
    }
    *value = s->sdk_pbus_data[address / 4];
    return MEMTX_OK;
}

static MemTxResult esp8266_phy_pbus_data_write(void *opaque, hwaddr address,
                                             uint64_t value, unsigned size,
                                             MemTxAttrs attrs)
{
    /* Only a validated control-word transaction changes this output window. */
    return MEMTX_ERROR;
}

static const MemoryRegionOps esp8266_phy_pbus_data_ops = {
    .read_with_attrs = esp8266_phy_pbus_data_read,
    .write_with_attrs = esp8266_phy_pbus_data_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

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

    if (!s->pbus_control_approx || address != 0 || size != 4) {
        return MEMTX_ERROR;
    }
    if (value == previous || value == (previous | SDK_PBUS_CONTROL_MODE_BIT0) ||
        value == (previous & ~SDK_PBUS_CONTROL_MODE_BIT0) ||
        (s->pbus_transfer_approx && value == (previous & ~SDK_PBUS_STROBE_BIT1))) {
        s->sdk_pbus_control = value;
        return MEMTX_OK;
    }
    return esp8266_phy_pbus_transfer(s, value);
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

static MemTxResult esp8266_phy_rf_channel_read(void *opaque, hwaddr address,
                                             uint64_t *value, unsigned size,
                                             MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;

    *value = 0;
    if (!s->rf_channel_control_approx || address != 0 || size != 4) {
        return MEMTX_ERROR;
    }
    *value = s->sdk_rf_channel_control;
    return MEMTX_OK;
}

static MemTxResult esp8266_phy_rf_channel_write(void *opaque, hwaddr address,
                                              uint64_t value, unsigned size,
                                              MemTxAttrs attrs)
{
    Esp8266PhyConfigState *s = opaque;
    uint32_t previous = s->sdk_rf_channel_control;

    if (!s->rf_channel_control_approx || address != 0 || size != 4 ||
        (value != previous &&
         value != (previous | SDK_RF_CHANNEL_CONTROL_FIELD) &&
         value != (previous & ~SDK_RF_CHANNEL_CONTROL_FIELD))) {
        return MEMTX_ERROR;
    }
    s->sdk_rf_channel_control = value;
    qemu_log_mask(LOG_UNIMP,
                  "esp8266.phy: approximate SDK RF-channel control field write\n");
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_phy_rf_channel_ops = {
    .read_with_attrs = esp8266_phy_rf_channel_read,
    .write_with_attrs = esp8266_phy_rf_channel_write,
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
    memcpy(s->sdk_pbus_data, s->sdk_pbus_data_initial, sizeof(s->sdk_pbus_data));
    s->model_pbus_transfer_count = 0;
    s->sdk_rf_channel_control = s->sdk_rf_channel_control_initial;
    for (unsigned i = 0; i < ARRAY_SIZE(s->dig_rx_words); i++) {
        s->dig_rx_words[i].value = s->dig_rx_words[i].initial;
    }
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
    if (s->pbus_transfer_approx) {
        if (!s->pbus_control_approx || !s->pbus_word_approx) {
            error_setg(errp, "esp8266.phy-config: pbus-transfer-approx requires "
                       "pbus-control-approx and pbus-word-approx");
            return;
        }
        if ((s->sdk_pbus_initial_word & SDK_PBUS_BUSY_BIT31) ||
            (s->sdk_pbus_control_initial & (SDK_PBUS_STROBE_BIT1 |
                                           SDK_PBUS_UNQUALIFIED_CONTROL_BIT16))) {
            error_setg(errp, "esp8266.phy-config: pbus-transfer-approx requires "
                       "idle initial status/control without bit16");
            return;
        }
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
    memcpy(s->sdk_pbus_data, s->sdk_pbus_data_initial, sizeof(s->sdk_pbus_data));
    memory_region_set_enabled(&s->pbus_data_mmio, s->pbus_transfer_approx);
    s->sdk_rf_channel_control = s->sdk_rf_channel_control_initial;
    memory_region_set_enabled(&s->rf_channel_control_mmio,
                              s->rf_channel_control_approx);
    for (unsigned i = 0; i < ARRAY_SIZE(s->dig_rx_words); i++) {
        Esp8266PhyRxWord *word = &s->dig_rx_words[i];

        word->value = word->initial;
        memory_region_set_enabled(&word->mmio, s->dig_rx_control_approx);
    }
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

    /* Emulator diagnostic, not an MMIO register or physical bus counter. */
    object_property_add_uint64_ptr(obj, "model-pbus-transfer-count",
                                  &s->model_pbus_transfer_count,
                                  OBJ_PROP_FLAG_READ);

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
    memory_region_init_io(&s->pbus_data_mmio, obj, &esp8266_phy_pbus_data_ops, s,
                          TYPE_ESP8266_PHY_CONFIG ".sdk-pbus-data",
                          ESP8266_PHY_PBUS_DATA_WORDS * 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->pbus_data_mmio);
    for (unsigned i = 0; i < ARRAY_SIZE(s->dig_rx_words); i++) {
        static const uint32_t masks[ESP8266_PHY_DIG_RX_WORDS] = {
            SDK_DIG_RX_CONTROL_BIT19, SDK_DIG_RX_TOGGLE_BIT0,
        };
        Esp8266PhyRxWord *word = &s->dig_rx_words[i];
        g_autofree char *name = g_strdup_printf(
            TYPE_ESP8266_PHY_CONFIG ".sdk-dig-rx-%u", i);

        word->owner = s;
        word->writable_mask = masks[i];
        memory_region_init_io(&word->mmio, obj, &esp8266_phy_dig_rx_ops,
                              word, name, 4);
        sysbus_init_mmio(SYS_BUS_DEVICE(obj), &word->mmio);
    }
    memory_region_init_io(&s->rf_channel_control_mmio, obj,
                          &esp8266_phy_rf_channel_ops, s,
                          TYPE_ESP8266_PHY_CONFIG ".sdk-rf-channel-control", 4);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->rf_channel_control_mmio);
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
    DEFINE_PROP_BOOL("pbus-transfer-approx", Esp8266PhyConfigState,
                     pbus_transfer_approx, false),
    DEFINE_PROP_UINT32("sdk-pbus-read-word0", Esp8266PhyConfigState,
                       sdk_pbus_data_initial[0], 0),
    DEFINE_PROP_UINT32("sdk-pbus-read-word1", Esp8266PhyConfigState,
                       sdk_pbus_data_initial[1], 0),
    DEFINE_PROP_UINT32("sdk-pbus-read-word2", Esp8266PhyConfigState,
                       sdk_pbus_data_initial[2], 0),
    DEFINE_PROP_UINT32("sdk-pbus-read-word3", Esp8266PhyConfigState,
                       sdk_pbus_data_initial[3], 0),
    DEFINE_PROP_UINT32("sdk-pbus-read-word4", Esp8266PhyConfigState,
                       sdk_pbus_data_initial[4], 0),
    DEFINE_PROP_BOOL("dig-rx-control-approx", Esp8266PhyConfigState,
                     dig_rx_control_approx, false),
    DEFINE_PROP_UINT32("sdk-dig-rx-control", Esp8266PhyConfigState,
                       dig_rx_words[0].initial, 0),
    DEFINE_PROP_UINT32("sdk-dig-rx-toggle", Esp8266PhyConfigState,
                       dig_rx_words[1].initial, 0),
    DEFINE_PROP_BOOL("rf-channel-control-approx", Esp8266PhyConfigState,
                     rf_channel_control_approx, false),
    DEFINE_PROP_UINT32("sdk-rf-channel-control", Esp8266PhyConfigState,
                       sdk_rf_channel_control_initial, 0),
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
