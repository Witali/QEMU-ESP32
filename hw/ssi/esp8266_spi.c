/*
 * ESP8266 SPI master frontend with separately enabled NOR array writes.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Register layout: official ESP8266 TRM 1.7 appendix 2 / spi_register.h.
 * Uses the same SSI/CS interface as this project's ESP32/C3/S3 controllers.
 * Transfers are synchronous and untimed; no DMA, slave or pad waveform model.
 */

#include "qemu/osdep.h"
#include "hw/ssi/esp8266_spi.h"
#include "hw/irq.h"
#include "hw/qdev-properties.h"
#include "migration/vmstate.h"
#include "qapi/error.h"
#include "qemu/bitops.h"
#include "qemu/log.h"
#include "qemu/module.h"

enum {
    CMD = 0x00, ADDR = 0x04, CTRL = 0x08, CTRL1 = 0x0c,
    RD_STATUS = 0x10, CTRL2 = 0x14, CLOCK = 0x18, USER = 0x1c,
    USER1 = 0x20, USER2 = 0x24, WR_STATUS = 0x28, PIN = 0x2c,
    SLAVE = 0x30, SLAVE1 = 0x34, SLAVE2 = 0x38, SLAVE3 = 0x3c,
    W0 = 0x40, EXT0 = 0xf0, EXT1 = 0xf4, EXT2 = 0xf8, EXT3 = 0xfc,
};

#define REG(s, r) ((s)->reg[(r) / 4])
#define TRANS_DONE BIT(4)
#define TRANS_ENABLE BIT(9)
#define TRANS_COUNT (0xfU << 23)
#define MULTILINE_READ (BIT(24) | BIT(23) | BIT(20) | BIT(14))
/* Set by the supplied ROM Enable_QMode before SPI_write_status(0x0200). */
#define WRSR_TWO_BYTES BIT(22)

static void esp8266_spi_update_irq(Esp8266SpiState *s)
{
    qemu_set_irq(s->irq, !!((REG(s, SLAVE) & TRANS_DONE) &&
                           (REG(s, SLAVE) & TRANS_ENABLE)));
}

static uint8_t esp8266_spi_buffer_byte(Esp8266SpiState *s, unsigned index)
{
    return s->reg[W0 / 4 + index / 4] >> ((index % 4) * 8);
}

static void esp8266_spi_buffer_put(Esp8266SpiState *s, unsigned index,
                                 uint8_t value)
{
    uint32_t *word = &s->reg[W0 / 4 + index / 4];

    *word = deposit32(*word, (index % 4) * 8, 8, value);
}

static bool esp8266_spi_allowed_opcode(Esp8266SpiState *s, uint8_t opcode)
{
    switch (opcode) {
    case 0x03: /* READ */
    case 0x0b: /* FAST READ */
    case 0x3b: /* DUAL OUTPUT READ */
    case 0x6b: /* QUAD OUTPUT READ */
    case 0xbb: /* DUAL I/O READ */
    case 0xeb: /* QUAD I/O READ */
    case 0x9f: /* JEDEC ID */
    case 0x05: /* STATUS1 */
    case 0x35: /* STATUS2 */
    case 0x06: /* WREN: permits status configuration, not array writes here. */
    case 0x04: /* WRDI */
    case 0x01: /* WRSR: status only; does not change cached array bytes. */
    case 0x31: /* WRSR2 */
    case 0xab: /* RELEASE POWER DOWN */
    case 0xb9: /* POWER DOWN */
        return true;
    case 0x02: /* PAGE PROGRAM */
    case 0x20: /* SECTOR ERASE */
    case 0xd8: /* BLOCK ERASE */
    case 0xc7: /* CHIP ERASE */
        return s->array_writable;
    default:
        return false;
    }
}

static bool esp8266_spi_transaction(Esp8266SpiState *s, uint8_t opcode,
                                    unsigned address_bytes, uint32_t address,
                                    unsigned dummy, const uint8_t *tx,
                                    unsigned tx_len, uint8_t *rx,
                                    unsigned rx_len)
{
    unsigned selected = (~REG(s, PIN)) & 7;
    unsigned count;

    if (!is_power_of_2(selected) || (selected & s->connected_cs) != selected ||
        !esp8266_spi_allowed_opcode(s, opcode) ||
        (REG(s, CTRL) & (BIT(26) | BIT(25)))) {
        return false;
    }
    s->busy = true;
    qemu_set_irq(s->cs[ctz32(selected)], 0);
    ssi_transfer(s->bus, opcode);
    for (unsigned i = address_bytes; i; i--) {
        ssi_transfer(s->bus, (address >> ((i - 1) * 8)) & 0xff);
    }
    for (unsigned i = 0; i < dummy; i++) {
        ssi_transfer(s->bus, 0xff);
    }
    for (unsigned i = 0; i < tx_len; i++) {
        ssi_transfer(s->bus, tx[i]);
    }
    for (unsigned i = 0; i < rx_len; i++) {
        rx[i] = ssi_transfer(s->bus, 0xff);
    }
    qemu_set_irq(s->cs[ctz32(selected)], 1);
    s->busy = false;
    count = ((REG(s, SLAVE) & TRANS_COUNT) >> 23) + 1;
    REG(s, SLAVE) = (REG(s, SLAVE) & ~TRANS_COUNT) |
                    ((count & 15) << 23) | TRANS_DONE;
    esp8266_spi_update_irq(s);
    return true;
}

static bool esp8266_spi_user(Esp8266SpiState *s)
{
    uint32_t user = REG(s, USER), user1 = REG(s, USER1);
    uint8_t opcode = REG(s, USER2);
    unsigned addr_bits = user & BIT(30) ? (user1 >> 26) + 1 : 0;
    unsigned tx_bits = user & BIT(27) ? ((user1 >> 17) & 511) + 1 : 0;
    unsigned rx_bits = user & BIT(28) ? ((user1 >> 8) & 511) + 1 : 0;
    unsigned dummy_bits = user & BIT(29) ? (user1 & 255) + 1 : 0;
    unsigned tx_start = user & BIT(25) ? 32 : 0;
    unsigned rx_start = user & BIT(24) ? 32 : 0;
    uint8_t tx[64], rx[64];

    if (!(user & BIT(31)) || (REG(s, USER2) >> 28) != 7 ||
        (addr_bits != 0 && addr_bits != 24) ||
        ((tx_bits | rx_bits | dummy_bits) & 7) ||
        tx_start + tx_bits / 8 > 64 || rx_start + rx_bits / 8 > 64 ||
        (user & (BIT(16) | (15U << 12) | BIT(11) | BIT(10) | BIT(0))) ||
        (REG(s, CTRL) & MULTILINE_READ)) {
        return false;
    }
    /*
     * Bound the whole frame, not just its first opcode. Extra MOSI bytes
     * must not become another command in a peripheral's parser.
     */
    switch (opcode) {
    case 0x03:
    case 0x0b:
        if (addr_bits != 24 || tx_bits || !rx_bits ||
            dummy_bits != (opcode == 0x0b ? 8 : 0)) {
            return false;
        }
        break;
    case 0x9f:
    case 0x05:
    case 0x35:
        if (addr_bits || tx_bits || dummy_bits || !rx_bits ||
            rx_bits > (opcode == 0x9f ? 24 : 8)) {
            return false;
        }
        break;
    case 0x01:
    case 0x31:
        if (addr_bits || rx_bits || dummy_bits ||
            (tx_bits != 8 && !(opcode == 0x01 && tx_bits == 16))) {
            return false;
        }
        break;
    case 0x06:
    case 0x04:
    case 0xb9:
        if (addr_bits || tx_bits || rx_bits || dummy_bits) {
            return false;
        }
        break;
    case 0xab:
        if (addr_bits || tx_bits ||
            !((!dummy_bits && !rx_bits) ||
              (dummy_bits == 24 && rx_bits == 8))) {
            return false;
        }
        break;
    case 0x02:
        if (!s->array_writable || addr_bits != 24 || !tx_bits ||
            rx_bits || dummy_bits) {
            return false;
        }
        break;
    case 0x20:
    case 0xd8:
        if (!s->array_writable || addr_bits != 24 || tx_bits ||
            rx_bits || dummy_bits) {
            return false;
        }
        break;
    case 0xc7:
        if (!s->array_writable || addr_bits || tx_bits || rx_bits ||
            dummy_bits) {
            return false;
        }
        break;
    default:
        return false;
    }
    for (unsigned i = 0; i < tx_bits / 8; i++) {
        tx[i] = esp8266_spi_buffer_byte(s, tx_start + i);
    }
    if (!esp8266_spi_transaction(s, opcode, addr_bits / 8,
                                 REG(s, ADDR) >> 8, dummy_bits / 8,
                                 tx, tx_bits / 8, rx, rx_bits / 8)) {
        return false;
    }
    for (unsigned i = 0; i < rx_bits / 8; i++) {
        esp8266_spi_buffer_put(s, rx_start + i, rx[i]);
    }
    return true;
}

static bool esp8266_spi_command(Esp8266SpiState *s, uint32_t command)
{
    uint8_t opcode, rx[64];
    uint8_t tx[64] = { 0 };
    unsigned addr_len = 0, dummy = 0, tx_len = 0, rx_len = 0;
    uint32_t address = REG(s, ADDR) & 0xffffff;
    bool status = false;

    switch (command) {
    case BIT(18):
        return esp8266_spi_user(s);
    case BIT(31):
        opcode = 0x03;
        if (REG(s, CTRL) & BIT(13)) {
            opcode = 0x0b;
            dummy = 1;
            if (REG(s, CTRL) & BIT(24)) {
                opcode = 0xeb;
                /* One mode byte and four dummy clocks on four wires. */
                dummy = 3;
            } else if (REG(s, CTRL) & BIT(23)) {
                opcode = 0xbb;
                dummy = 1; /* Mode byte on two address/data wires. */
            } else if (REG(s, CTRL) & BIT(20)) {
                opcode = 0x6b;
            } else if (REG(s, CTRL) & BIT(14)) {
                opcode = 0x3b;
            }
        }
        addr_len = 3;
        rx_len = REG(s, ADDR) >> 24;
        if (!rx_len || rx_len > sizeof(rx)) {
            return false;
        }
        break;
    case BIT(30):
        opcode = 0x06;
        break;
    case BIT(29):
        opcode = 0x04;
        break;
    case BIT(28):
        opcode = 0x9f;
        rx_len = 3;
        break;
    case BIT(27):
        opcode = 0x05;
        rx_len = 1;
        status = true;
        break;
    case BIT(26):
        opcode = 0x01;
        tx[0] = REG(s, RD_STATUS);
        tx[1] = REG(s, RD_STATUS) >> 8;
        tx_len = REG(s, CTRL) & WRSR_TWO_BYTES ? 2 : 1;
        break;
    case BIT(25):
        opcode = 0x02;
        addr_len = 3;
        /* The real ROM packs the byte count into ADDR[31:24]. */
        tx_len = REG(s, ADDR) >> 24;
        if (!tx_len || tx_len > sizeof(tx)) {
            return false;
        }
        for (unsigned i = 0; i < tx_len; i++) {
            tx[i] = esp8266_spi_buffer_byte(s, i);
        }
        break;
    case BIT(24):
        opcode = 0x20;
        addr_len = 3;
        break;
    case BIT(23):
        opcode = 0xd8;
        addr_len = 3;
        break;
    case BIT(22):
        opcode = 0xc7;
        break;
    case BIT(21):
        opcode = 0xb9;
        break;
    case BIT(20):
        opcode = 0xab;
        dummy = 3;
        rx_len = 1;
        break;
    default:
        return false;
    }
    if (!esp8266_spi_transaction(s, opcode, addr_len, address, dummy,
                                 tx, tx_len, rx, rx_len)) {
        return false;
    }
    if (status) {
        REG(s, RD_STATUS) = rx[0];
    } else {
        for (unsigned i = 0; i < rx_len; i++) {
            esp8266_spi_buffer_put(s, i, rx[i]);
        }
    }
    return true;
}

static bool esp8266_spi_register(hwaddr address)
{
    return address <= SLAVE3 || (address >= W0 && address < W0 + 64) ||
           address >= EXT0;
}

static MemTxResult esp8266_spi_read(void *opaque, hwaddr address,
                                  uint64_t *value, unsigned size,
                                  MemTxAttrs attrs)
{
    Esp8266SpiState *s = opaque;

    if (!esp8266_spi_register(address)) {
        return MEMTX_ERROR;
    }
    *value = address == EXT2 ? s->busy : REG(s, address);
    return MEMTX_OK;
}

static void esp8266_spi_reset(DeviceState *dev)
{
    Esp8266SpiState *s = ESP8266_SPI(dev);

    memset(s->reg, 0, sizeof(s->reg));
    REG(s, CTRL) = BIT(13);
    REG(s, CLOCK) = BIT(31) | (3 << 12) | (1 << 6) | 3;
    REG(s, USER) = BIT(31) | BIT(6);
    REG(s, USER1) = 23U << 26;
    REG(s, USER2) = 7U << 28;
    REG(s, PIN) = 6;
    REG(s, SLAVE) = TRANS_ENABLE;
    s->busy = false;
    for (unsigned i = 0; i < ARRAY_SIZE(s->cs); i++) {
        qemu_set_irq(s->cs[i], 1);
    }
    esp8266_spi_update_irq(s);
}

static MemTxResult esp8266_spi_write(void *opaque, hwaddr address,
                                   uint64_t value, unsigned size,
                                   MemTxAttrs attrs)
{
    Esp8266SpiState *s = opaque;

    if (!esp8266_spi_register(address) || address == EXT2) {
        return MEMTX_ERROR;
    }
    if (address == CMD) {
        if (value && !esp8266_spi_command(s, value)) {
            qemu_log_mask(LOG_UNIMP,
                          "esp8266.spi: unsupported/readonly transaction\n");
            return MEMTX_ERROR;
        }
    } else if (address == SLAVE) {
        if (value & BIT(30)) {
            return MEMTX_ERROR;
        }
        if (value & BIT(31)) {
            esp8266_spi_reset(DEVICE(s));
        } else {
            REG(s, SLAVE) = (value & ~TRANS_COUNT) |
                            (REG(s, SLAVE) & TRANS_COUNT);
            esp8266_spi_update_irq(s);
        }
    } else {
        REG(s, address) = value;
    }
    return MEMTX_OK;
}

static const MemoryRegionOps esp8266_spi_ops = {
    .read_with_attrs = esp8266_spi_read,
    .write_with_attrs = esp8266_spi_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void esp8266_spi_realize(DeviceState *dev, Error **errp)
{
    if (ESP8266_SPI(dev)->connected_cs & ~7) {
        error_setg(errp, "esp8266.spi: connected-cs must fit three outputs");
    }
}

static void esp8266_spi_init(Object *obj)
{
    Esp8266SpiState *s = ESP8266_SPI(obj);

    memory_region_init_io(&s->mmio, obj, &esp8266_spi_ops, s,
                          TYPE_ESP8266_SPI, 0x100);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->mmio);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irq);
    s->bus = ssi_create_bus(DEVICE(obj), "spi");
    qdev_init_gpio_out_named(DEVICE(obj), s->cs, SSI_GPIO_CS, 3);
}

static const Property esp8266_spi_properties[] = {
    DEFINE_PROP_UINT8("connected-cs", Esp8266SpiState, connected_cs, 0),
    DEFINE_PROP_END_OF_LIST(),
};

static const VMStateDescription esp8266_spi_vmstate = {
    .name = TYPE_ESP8266_SPI,
    .unmigratable = true,
};

static void esp8266_spi_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = esp8266_spi_realize;
    device_class_set_legacy_reset(dc, esp8266_spi_reset);
    device_class_set_props(dc, esp8266_spi_properties);
    dc->vmsd = &esp8266_spi_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_spi_type = {
    .name = TYPE_ESP8266_SPI,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266SpiState),
    .instance_init = esp8266_spi_init,
    .class_init = esp8266_spi_class_init,
};

static void esp8266_spi_register_types(void)
{
    type_register_static(&esp8266_spi_type);
}

type_init(esp8266_spi_register_types)
