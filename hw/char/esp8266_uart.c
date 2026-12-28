/*
 * ESP8266 bring-up UART: untimed console, FIFO loopback and basic interrupts.
 * Register authority: ESP8266 Technical Reference v1.7, UART appendix.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "hw/char/esp8266_uart.h"
#include "hw/irq.h"
#include "hw/qdev-properties.h"
#include "hw/qdev-properties-system.h"
#include "hw/registerfields.h"
#include "migration/vmstate.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "qemu/timer.h"

REG32(FIFO, 0x00)
REG32(INT_RAW, 0x04)
REG32(INT_ST, 0x08)
REG32(INT_ENA, 0x0c)
REG32(INT_CLR, 0x10)
REG32(CLKDIV, 0x14)
REG32(STATUS, 0x1c)
REG32(CONF0, 0x20)
REG32(CONF1, 0x24)
REG32(LOWPULSE, 0x28)
REG32(HIGHPULSE, 0x2c)
REG32(DATE, 0x78)
REG32(ID, 0x7c)

#define RX_FULL BIT(0)
#define TX_EMPTY BIT(1)
#define RX_OVERFLOW BIT(4)
#define INT_MASK 0x1ff
#define LOOPBACK BIT(14)
#define RX_RESET BIT(17)
#define TX_RESET BIT(18)
#define FIFO_SIZE 128

static void esp8266_uart_update_irq(Esp8266UartState *s)
{
    s->regs[R_INT_ST] = s->regs[R_INT_RAW] & s->regs[R_INT_ENA];
    qemu_set_irq(s->irq, s->regs[R_INT_ST] != 0);
}

static void esp8266_uart_rx_condition(Esp8266UartState *s)
{
    if (fifo8_num_used(&s->rx_fifo) > (s->regs[R_CONF1] & 0x7f)) {
        s->regs[R_INT_RAW] |= RX_FULL;
    }
    esp8266_uart_update_irq(s);
}

static int esp8266_uart_can_receive(void *opaque)
{
    Esp8266UartState *s = opaque;

    return s->tx_only || (s->regs[R_CONF0] & RX_RESET) ?
           0 : fifo8_num_free(&s->rx_fifo);
}

static void esp8266_uart_receive(void *opaque, const uint8_t *buf, int size)
{
    Esp8266UartState *s = opaque;

    if (s->tx_only || (s->regs[R_CONF0] & RX_RESET)) {
        return;
    }
    for (int i = 0; i < size; i++) {
        if (fifo8_is_full(&s->rx_fifo)) {
            s->regs[R_INT_RAW] |= RX_OVERFLOW;
            break;
        }
        fifo8_push(&s->rx_fifo, buf[i]);
    }
    esp8266_uart_rx_condition(s);
}

static void esp8266_uart_remove_watch(Esp8266UartState *s)
{
    if (s->tx_watch) {
        g_source_remove(s->tx_watch);
        s->tx_watch = 0;
    }
}

/* Bounded, untimed drain. A blocked host backend retains the queued byte. */
static gboolean esp8266_uart_transmit(void *unused, GIOCondition cond,
                                     void *opaque)
{
    Esp8266UartState *s = opaque;
    bool progressed = false;

    s->tx_watch = 0;
    while (!fifo8_is_empty(&s->tx_fifo)) {
        uint8_t byte = fifo8_peek(&s->tx_fifo);

        if (s->regs[R_CONF0] & LOOPBACK) {
            esp8266_uart_receive(s, &byte, 1);
        } else if (qemu_chr_fe_backend_open(&s->chr) &&
                   qemu_chr_fe_write(&s->chr, &byte, 1) != 1) {
            s->tx_watch = qemu_chr_fe_add_watch(&s->chr, G_IO_OUT | G_IO_HUP,
                                               esp8266_uart_transmit, s);
            break;
        }
        fifo8_pop(&s->tx_fifo);
        if (s->trace_timestamps && byte == '\n' &&
            !(s->regs[R_CONF0] & LOOPBACK) &&
            qemu_chr_fe_backend_open(&s->chr)) {
            /* Diagnostic backend acceptance time, not UART pin timing. */
            qemu_log_mask(LOG_GUEST_ERROR,
                          "esp8266.uart: diagnostic line tx-only=%d "
                          "virtual-ns=%" PRId64 "\n", s->tx_only,
                          qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
        }
        progressed = true;
    }
    if (progressed && fifo8_num_used(&s->tx_fifo) <
        ((s->regs[R_CONF1] >> 8) & 0x7f)) {
        s->regs[R_INT_RAW] |= TX_EMPTY;
    }
    esp8266_uart_update_irq(s);
    return G_SOURCE_REMOVE;
}

static uint64_t esp8266_uart_read(void *opaque, hwaddr addr, unsigned size)
{
    Esp8266UartState *s = opaque;
    uint32_t byte;

    switch (addr) {
    case A_FIFO:
        if (fifo8_is_empty(&s->rx_fifo)) {
            return 0;
        }
        byte = fifo8_pop(&s->rx_fifo);
        qemu_chr_fe_accept_input(&s->chr);
        return byte;
    case A_STATUS:
        return fifo8_num_used(&s->rx_fifo) |
               (fifo8_num_used(&s->tx_fifo) << 16);
    case A_LOWPULSE:
    case A_HIGHPULSE:
        return 0xfffff;
    case A_INT_CLR:
        return 0;
    case A_INT_RAW:
    case A_INT_ST:
    case A_INT_ENA:
    case A_CLKDIV:
    case A_CONF0:
    case A_CONF1:
    case A_DATE:
    case A_ID:
        return s->regs[addr / 4];
    default:
        qemu_log_mask(LOG_UNIMP, "%s: unimplemented read at 0x%" HWADDR_PRIx
                      "\n", TYPE_ESP8266_UART, addr);
        return 0;
    }
}

static void esp8266_uart_write(void *opaque, hwaddr addr, uint64_t value,
                               unsigned size)
{
    Esp8266UartState *s = opaque;

    switch (addr) {
    case A_FIFO:
        if (s->regs[R_CONF0] & TX_RESET) {
            break;
        }
        if (fifo8_is_full(&s->tx_fifo)) {
            qemu_log_mask(LOG_GUEST_ERROR, "%s: TX FIFO full\n",
                          TYPE_ESP8266_UART);
            break;
        }
        fifo8_push(&s->tx_fifo, value);
        if (!s->tx_watch) {
            esp8266_uart_transmit(NULL, G_IO_OUT, s);
        }
        break;
    case A_INT_ENA:
        s->regs[R_INT_ENA] = value & INT_MASK;
        break;
    case A_INT_CLR:
        s->regs[R_INT_RAW] &= ~(value & INT_MASK);
        esp8266_uart_rx_condition(s);
        break;
    case A_CLKDIV:
        s->regs[R_CLKDIV] = value & 0xfffff;
        break;
    case A_CONF0:
        s->regs[R_CONF0] = value & 0x1ffffff;
        if (value & RX_RESET) {
            fifo8_reset(&s->rx_fifo);
        }
        if (value & TX_RESET) {
            esp8266_uart_remove_watch(s);
            fifo8_reset(&s->tx_fifo);
        }
        qemu_chr_fe_accept_input(&s->chr);
        break;
    case A_CONF1:
        s->regs[R_CONF1] = value & 0xffff7f7f;
        if (value & BIT(31)) {
            qemu_log_mask(LOG_UNIMP, "%s: RX timeout not implemented\n",
                          TYPE_ESP8266_UART);
        }
        esp8266_uart_rx_condition(s);
        break;
    case A_DATE:
    case A_ID:
        s->regs[addr / 4] = value;
        break;
    default:
        qemu_log_mask(LOG_UNIMP, "%s: unimplemented write at 0x%" HWADDR_PRIx
                      "\n", TYPE_ESP8266_UART, addr);
        break;
    }
    esp8266_uart_update_irq(s);
}

static bool esp8266_uart_access(void *opaque, hwaddr addr, unsigned size,
                               bool is_write, MemTxAttrs attrs)
{
    /* ROM uses words; the stock SDK console also accesses FIFO as a byte. */
    return size == 4 || (addr == A_FIFO && size == 1);
}

static const MemoryRegionOps esp8266_uart_ops = {
    .read = esp8266_uart_read,
    .write = esp8266_uart_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid = { .min_access_size = 1, .max_access_size = 4,
               .accepts = esp8266_uart_access },
    /* Do not widen FIFO byte writes into reads or multiple queue operations. */
    .impl = { .min_access_size = 1, .max_access_size = 4 },
};

static void esp8266_uart_reset(DeviceState *dev)
{
    Esp8266UartState *s = ESP8266_UART(dev);

    esp8266_uart_remove_watch(s);
    fifo8_reset(&s->rx_fifo);
    fifo8_reset(&s->tx_fifo);
    memset(s->regs, 0, sizeof(s->regs));
    s->regs[R_CLKDIV] = 0x2b6;
    s->regs[R_CONF0] = 0x1c;
    s->regs[R_CONF1] = 0x6060;
    s->regs[R_DATE] = 0x62000;
    s->regs[R_ID] = 0x500;
    esp8266_uart_update_irq(s);
    qemu_chr_fe_accept_input(&s->chr);
}

static void esp8266_uart_realize(DeviceState *dev, Error **errp)
{
    Esp8266UartState *s = ESP8266_UART(dev);

    qemu_chr_fe_set_handlers(&s->chr, esp8266_uart_can_receive,
                             esp8266_uart_receive, NULL, NULL, s, NULL, true);
}

static void esp8266_uart_init(Object *obj)
{
    Esp8266UartState *s = ESP8266_UART(obj);

    memory_region_init_io(&s->iomem, obj, &esp8266_uart_ops, s,
                          TYPE_ESP8266_UART, 0x80);
    sysbus_init_mmio(SYS_BUS_DEVICE(obj), &s->iomem);
    sysbus_init_irq(SYS_BUS_DEVICE(obj), &s->irq);
    fifo8_create(&s->rx_fifo, FIFO_SIZE);
    fifo8_create(&s->tx_fifo, FIFO_SIZE);
}

static void esp8266_uart_finalize(Object *obj)
{
    Esp8266UartState *s = ESP8266_UART(obj);

    esp8266_uart_remove_watch(s);
    fifo8_destroy(&s->rx_fifo);
    fifo8_destroy(&s->tx_fifo);
}

static const VMStateDescription esp8266_uart_vmstate = {
    .name = TYPE_ESP8266_UART,
    .unmigratable = true,
};

static const Property esp8266_uart_properties[] = {
    DEFINE_PROP_CHR("chardev", Esp8266UartState, chr),
    DEFINE_PROP_BOOL("tx-only", Esp8266UartState, tx_only, false),
    DEFINE_PROP_BOOL("trace-timestamps", Esp8266UartState,
                     trace_timestamps, false),
    DEFINE_PROP_END_OF_LIST(),
};

static void esp8266_uart_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = esp8266_uart_realize;
    device_class_set_legacy_reset(dc, esp8266_uart_reset);
    device_class_set_props(dc, esp8266_uart_properties);
    dc->vmsd = &esp8266_uart_vmstate;
    dc->user_creatable = false;
}

static const TypeInfo esp8266_uart_type = {
    .name = TYPE_ESP8266_UART,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp8266UartState),
    .instance_init = esp8266_uart_init,
    .instance_finalize = esp8266_uart_finalize,
    .class_init = esp8266_uart_class_init,
};

static void esp8266_uart_register_types(void)
{
    type_register_static(&esp8266_uart_type);
}

type_init(esp8266_uart_register_types)
