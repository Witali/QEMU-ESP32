/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Production GDMA walks in bounded mock RAM; no guest or MMIO payload. */
#include "qemu/osdep.h"
#include "qemu/module.h"
#include "hw/dma/esp_gdma.h"
#include "hw/irq.h"
#include "sysemu/dma.h"
#include "qemu/error-report.h"

#define CHECK(c) do { \
    checks++; \
    if (!(c)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static unsigned checks, io_calls, payload_writes;
static ESPGdmaClass model;
static ESPGdmaState device;
static DmaConfigState channels[ESP_GDMA_CONF_COUNT][16];
static uint8_t ram[65536];
static uint32_t fail_write;
static int irq_levels[32];
static unsigned live_walk_tables;

static GHashTable *checked_walk_new(GHashFunc hash, GEqualFunc equal)
{
    GHashTable *table = g_hash_table_new(hash, equal);

    CHECK(table != NULL);
    live_walk_tables++;
    return table;
}

static void checked_walk_destroy(GHashTable *table)
{
    CHECK(live_walk_tables > 0);
    live_walk_tables--;
    g_hash_table_destroy(table);
}

static uint32_t address(unsigned offset)
{
    return (model.ram_addr & 0xfff00000) + offset;
}

MemTxResult address_space_rw(AddressSpace *as, hwaddr addr, MemTxAttrs attrs,
                             void *buffer, hwaddr length, bool is_write)
{
    uint32_t base = address(0);

    /* A regression must fail safely rather than hanging the test process. */
    CHECK(++io_calls <= 4096);
    CHECK(as == &device.dma_as);
    if (addr < base || length > sizeof(ram) ||
        addr - base > sizeof(ram) - length ||
        (is_write && addr == fail_write)) {
        return MEMTX_ERROR;
    }
    if (is_write) {
        memcpy(ram + addr - base, buffer, length);
        payload_writes += length && addr - base >= 0x4000;
    } else {
        memcpy(buffer, ram + addr - base, length);
    }
    return MEMTX_OK;
}

static void checked_irq(qemu_irq irq, int level)
{
    uintptr_t index = (uintptr_t) irq;

    CHECK(index >= 1 && index <= G_N_ELEMENTS(irq_levels));
    irq_levels[index - 1] = level;
}

static void checked_report(const char *format, ...)
{
    CHECK(false);
}

#undef ESP_GDMA
#define ESP_GDMA(obj) ((ESPGdmaState *)(obj))
#undef ESP_GDMA_GET_CLASS
#define ESP_GDMA_GET_CLASS(obj) (&model)
#undef type_init
#define type_init(fn)
#define qemu_set_irq checked_irq
#define qemu_irq_lower(irq) checked_irq((irq), 0)
#define error_report checked_report
#define g_hash_table_new checked_walk_new
#define g_hash_table_destroy checked_walk_destroy
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../../hw/dma/esp_gdma.c"
#pragma GCC diagnostic pop
#undef error_report
#undef g_hash_table_destroy
#undef g_hash_table_new
#undef qemu_set_irq
#undef qemu_irq_lower
#undef type_init

static unsigned channel;

static DmaConfigState *state(unsigned dir)
{
    return &channels[dir][channel];
}

static void prepare(void)
{
    CHECK(live_walk_tables == 0);
    memset(&device, 0, sizeof(device));
    memset(channels, 0, sizeof(channels));
    memset(ram, 0xcc, sizeof(ram));
    memset(irq_levels, 0, sizeof(irq_levels));
    for (unsigned dir = 0; dir < ESP_GDMA_CONF_COUNT; dir++) {
        device.ch_conf[dir] = channels[dir];
        for (unsigned ch = 0; ch < model.m_channel_count; ch++) {
            channels[dir][ch].int_state.irq =
                (qemu_irq) (uintptr_t) (1 + dir * 16 + ch);
            channels[dir][ch].int_state.ena = UINT32_MAX;
        }
    }
    fail_write = 0;
    io_calls = payload_writes = 0;
}

static void descriptor(unsigned offset, unsigned length, unsigned size,
                       unsigned buffer, unsigned next, bool eof)
{
    GdmaLinkedList node = { 0 };

    node.config.length = length;
    node.config.size = size;
    node.config.owner = 1;
    node.config.suc_eof = eof;
    node.buf_addr = address(buffer);
    node.next_addr = next ? address(next) : 0;
    memcpy(ram + offset, &node, sizeof(node));
}

static GdmaLinkedList saved(unsigned offset)
{
    GdmaLinkedList node;

    memcpy(&node, ram + offset, sizeof(node));
    return node;
}

static void link(unsigned dir, unsigned offset)
{
    state(dir)->link = address(offset) & R_GDMA_OUT_LINK_ADDR_MASK;
}

static void expect_error(unsigned dir)
{
    uint32_t error = dir == ESP_GDMA_IN_IDX ?
        R_GDMA_INTERRUPT_IN_DSCR_ERR_MASK : R_GDMA_INTERRUPT_OUT_DSCR_ERR_MASK;
    uint32_t done = dir == ESP_GDMA_IN_IDX ?
        R_GDMA_INTERRUPT_IN_DONE_MASK : R_GDMA_INTERRUPT_OUT_DONE_MASK;
    DmaIntState *irq = &state(dir)->int_state;

    CHECK(irq->raw & error);
    CHECK(!(irq->raw & done));
    CHECK(irq->st == (irq->raw & irq->ena));
    CHECK(irq_levels[dir * 16 + channel] == 1);
    CHECK(io_calls < 100);
}

static void start_memory(void)
{
    state(ESP_GDMA_IN_IDX)->conf0 = R_GDMA_IN_CONF0_MEM_TRANS_EN_MASK;
    state(ESP_GDMA_OUT_IDX)->link |= R_GDMA_OUT_LINK_START_MASK;
    state(ESP_GDMA_IN_IDX)->link |= R_GDMA_IN_LINK_START_MASK;
    esp_gdma_check_and_start_mem_transfer(&device, channel);
}

static void test_detector(void)
{
    g_auto(GdmaDescriptorWalk) walk = esp_gdma_walk_start(0);
    bool accepted = true;

    for (unsigned i = 1; i < 10000; i++) {
        accepted = esp_gdma_walk_next(&walk, i);
        CHECK(accepted);
    }
    esp_gdma_walk_reset(&walk, 0);
    for (unsigned i = 1; i < 200 && accepted; i++) {
        unsigned next = i < 20 ? i : 20 + (i - 20) % 7;
        accepted = esp_gdma_walk_next(&walk, next);
    }
    CHECK(!accepted);
}

static void test_peripheral(unsigned dir, bool ring)
{
    uint8_t data[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    uint8_t output[8] = { 0 };
    bool success;

    prepare();
    descriptor(0x1000, 3, 3, 0x4000, ring ? 0x1000 : 0x1010, false);
    descriptor(0x1010, 0, 0, 0x4100, 0x1020, false);
    descriptor(0x1020, 5, 5, 0x4200, 0, true);
    link(dir, 0x1000);
    if (dir == ESP_GDMA_OUT_IDX) {
        memcpy(ram + 0x4000, data, 3);
        memcpy(ram + 0x4200, data + 3, 5);
        if (!ring) {
            state(dir)->conf0 = R_GDMA_OUT_CONF0_AUTO_WRBACK_MASK;
            state(dir)->conf1 = R_GDMA_OUT_CONF1_CHECK_OWNER_MASK;
        }
        success = esp_gdma_read_channel(&device, channel, output, sizeof(output));
        CHECK(success);
        if (ring) {
            const uint8_t expected[] = { 1, 2, 3, 1, 2, 3, 1, 2 };
            CHECK(memcmp(output, expected, sizeof(output)) == 0);
        } else {
            CHECK(memcmp(output, data, sizeof(data)) == 0);
            CHECK(!saved(0x1000).config.owner && !saved(0x1020).config.owner);
            CHECK(state(dir)->suc_eof_desc_addr == address(0x1020));
        }
        CHECK(state(dir)->int_state.raw & R_GDMA_INTERRUPT_OUT_DONE_MASK);
    } else {
        if (!ring) {
            state(dir)->conf1 = R_GDMA_IN_CONF1_CHECK_OWNER_MASK;
        }
        success = esp_gdma_write_channel(&device, channel, data, sizeof(data));
        CHECK(success);
        if (ring) {
            CHECK(memcmp(ram + 0x4000, data + 6, 2) == 0);
        } else {
            CHECK(memcmp(ram + 0x4000, data, 3) == 0);
            CHECK(memcmp(ram + 0x4200, data + 3, 5) == 0);
            CHECK(saved(0x1020).config.length == 5);
            CHECK(state(dir)->suc_eof_desc_addr == address(0x1020));
        }
        CHECK(state(dir)->int_state.raw & R_GDMA_INTERRUPT_IN_DONE_MASK);
    }
}

static void test_nonprogress(unsigned dir, bool pair)
{
    uint8_t data[8] = { 0 };
    bool success;

    prepare();
    descriptor(0x1000, 0, 0, 0x4000, pair ? 0x1010 : 0x1000, false);
    descriptor(0x1010, 0, 0, 0x4100, 0x1000, false);
    link(dir, 0x1000);
    success = dir == ESP_GDMA_OUT_IDX ?
        esp_gdma_read_channel(&device, channel, data, sizeof(data)) :
        esp_gdma_write_channel(&device, channel, data, sizeof(data));
    CHECK(!success && payload_writes == 0);
    expect_error(dir);
}

static void test_empty_request(unsigned dir)
{
    uint8_t data = 0;
    bool success;

    prepare();
    descriptor(0x1000, 0, 0, 0x4000, 0x1000, false);
    link(dir, 0x1000);
    success = dir == ESP_GDMA_OUT_IDX ?
        esp_gdma_read_channel(&device, channel, &data, 0) :
        esp_gdma_write_channel(&device, channel, &data, 0);
    CHECK(success && payload_writes == 0);
}

static void test_memory_layout(const unsigned *out_sizes, unsigned out_count,
                               const unsigned *in_sizes, unsigned in_count)
{
    unsigned total_out = 0, total_in = 0;

    prepare();
    for (unsigned i = 0; i < out_count; i++) {
        descriptor(0x1000 + 16 * i, out_sizes[i], out_sizes[i],
                   0x4000 + total_out, i + 1 < out_count ? 0x1010 + 16 * i : 0,
                   i + 1 == out_count);
        total_out += out_sizes[i];
    }
    for (unsigned i = 0; i < in_count; i++) {
        descriptor(0x2000 + 16 * i, 0, in_sizes[i], 0x5000 + total_in,
                   i + 1 < in_count ? 0x2010 + 16 * i : 0, false);
        total_in += in_sizes[i];
    }
    CHECK(total_out <= total_in);
    for (unsigned i = 0; i < total_out; i++) {
        ram[0x4000 + i] = i * 13 + 7;
    }
    link(ESP_GDMA_OUT_IDX, 0x1000);
    link(ESP_GDMA_IN_IDX, 0x2000);
    state(ESP_GDMA_OUT_IDX)->conf0 = R_GDMA_OUT_CONF0_AUTO_WRBACK_MASK;
    start_memory();
    CHECK(memcmp(ram + 0x4000, ram + 0x5000, total_out) == 0);
    CHECK(ram[0x5000 + total_out] == 0xcc);
    CHECK(state(ESP_GDMA_OUT_IDX)->int_state.raw & R_GDMA_INTERRUPT_OUT_DONE_MASK);
    CHECK(state(ESP_GDMA_IN_IDX)->int_state.raw & R_GDMA_INTERRUPT_IN_DONE_MASK);
    CHECK(!(state(ESP_GDMA_OUT_IDX)->int_state.raw & R_GDMA_INTERRUPT_OUT_DSCR_ERR_MASK));
    CHECK(!(state(ESP_GDMA_IN_IDX)->int_state.raw & R_GDMA_INTERRUPT_IN_DSCR_ERR_MASK));
    CHECK(state(ESP_GDMA_OUT_IDX)->suc_eof_desc_addr == address(0x1000 + 16 * (out_count - 1)));
    CHECK(!saved(0x1000).config.owner);
}

static void test_memory_cycle(unsigned mode)
{
    prepare();
    descriptor(0x1000, mode == 0 ? 0 : 4, 4, 0x4000,
               mode == 2 ? 0 : 0x1000, mode == 2);
    descriptor(0x2000, 0, mode == 2 ? 0 : 4, 0x5000, 0x2000, false);
    link(ESP_GDMA_OUT_IDX, 0x1000);
    link(ESP_GDMA_IN_IDX, 0x2000);
    start_memory();
    expect_error(mode == 2 ? ESP_GDMA_IN_IDX : ESP_GDMA_OUT_IDX);
    CHECK(!(state(ESP_GDMA_OUT_IDX)->int_state.raw & R_GDMA_INTERRUPT_OUT_DONE_MASK));
    CHECK(!(state(ESP_GDMA_IN_IDX)->int_state.raw & R_GDMA_INTERRUPT_IN_DONE_MASK));
}

static void test_memory_ring(void)
{
    prepare();
    descriptor(0x1000, 15, 15, 0x4000, 0x1000, true);
    descriptor(0x2000, 0, 3, 0x5000, 0x2000, false);
    for (unsigned i = 0; i < 15; i++) {
        ram[0x4000 + i] = i + 1;
    }
    link(ESP_GDMA_OUT_IDX, 0x1000);
    link(ESP_GDMA_IN_IDX, 0x2000);
    start_memory();
    CHECK(memcmp(ram + 0x5000, ram + 0x4000 + 12, 3) == 0);
    CHECK(state(ESP_GDMA_OUT_IDX)->int_state.raw & R_GDMA_INTERRUPT_OUT_DONE_MASK);
    CHECK(state(ESP_GDMA_IN_IDX)->int_state.raw & R_GDMA_INTERRUPT_IN_DONE_MASK);
    CHECK(saved(0x2000).config.length == 3);
}

static void test_reset(void)
{
    test_memory_cycle(0);
    esp_gdma_write_int_state(&state(ESP_GDMA_OUT_IDX)->int_state,
                             GDMA_INT_CLR_REG, UINT32_MAX);
    CHECK(state(ESP_GDMA_OUT_IDX)->int_state.raw == 0);
    CHECK(irq_levels[ESP_GDMA_OUT_IDX * 16 + channel] == 0);
    test_memory_cycle(2);
    esp_gdma_reset_hold((Object *) &device, RESET_TYPE_COLD);
    for (unsigned dir = 0; dir < ESP_GDMA_CONF_COUNT; dir++) {
        CHECK(state(dir)->link == 0 && state(dir)->int_state.raw == 0);
        CHECK(state(dir)->int_state.ena == 0 && state(dir)->int_state.st == 0);
        CHECK(state(dir)->status == R_GDMA_INFIFO_STATUS_FIFO_EMPTY_MASK);
        CHECK(irq_levels[dir * 16 + channel] == 0);
    }
}

static void test_writeback(unsigned mode)
{
    uint8_t data[4] = { 1, 2, 3, 4 };
    bool success;

    prepare();
    descriptor(0x1000, 4, 4, 0x4000, 0, true);
    descriptor(0x2000, 0, mode == 2 || mode == 5 ? 8 : 4,
               0x5000, 0, false);
    link(ESP_GDMA_OUT_IDX, 0x1000);
    link(ESP_GDMA_IN_IDX, 0x2000);
    state(ESP_GDMA_OUT_IDX)->conf0 = R_GDMA_OUT_CONF0_AUTO_WRBACK_MASK;
    fail_write = address(mode == 0 || mode == 3 ? 0x1000 : 0x2000);
    if (mode < 3) {
        success = mode == 0 ?
            esp_gdma_read_channel(&device, channel, data, sizeof(data)) :
            esp_gdma_write_channel(&device, channel, data, sizeof(data));
        CHECK(!success);
    } else {
        start_memory();
    }
    expect_error(mode == 0 || mode == 3 ? ESP_GDMA_OUT_IDX : ESP_GDMA_IN_IDX);
}

static void test_late_writeback(bool receive)
{
    prepare();
    descriptor(0x1000, 2, 2, 0x4000, 0x1010, false);
    descriptor(0x1010, 2, 2, 0x4002, 0, true);
    descriptor(0x2000, 0, 8, 0x5000, 0, false);
    link(ESP_GDMA_OUT_IDX, 0x1000);
    link(ESP_GDMA_IN_IDX, 0x2000);
    state(ESP_GDMA_OUT_IDX)->conf0 = R_GDMA_OUT_CONF0_AUTO_WRBACK_MASK;
    fail_write = address(receive ? 0x2000 : 0x1010);
    start_memory();
    expect_error(receive ? ESP_GDMA_IN_IDX : ESP_GDMA_OUT_IDX);
    CHECK(live_walk_tables == 0);
}

int main(void)
{
    const uint32_t bases[] = { 0x3fc80000, 0x40800000, 0x4ff00000 };
    const unsigned counts[] = { 1, 2, 3, 5 };
    const unsigned tx_a[] = { 5, 0, 7, 3 }, rx_a[] = { 6, 0, 4, 5 };
    const unsigned tx_b[] = { 8 }, rx_b[] = { 3, 3, 4 };
    const unsigned tx_c[] = { 3, 5 }, rx_c[] = { 12 };

    test_detector();
    for (unsigned b = 0; b < G_N_ELEMENTS(bases); b++) {
        for (unsigned c = 0; c < G_N_ELEMENTS(counts); c++) {
            model.ram_addr = bases[b];
            model.m_channel_count = counts[c];
            channel = counts[c] - 1;
            for (unsigned dir = 0; dir < ESP_GDMA_CONF_COUNT; dir++) {
                test_peripheral(dir, false);
                test_peripheral(dir, true);
                test_nonprogress(dir, false);
                test_nonprogress(dir, true);
                test_empty_request(dir);
            }
            test_memory_layout(tx_a, G_N_ELEMENTS(tx_a), rx_a, G_N_ELEMENTS(rx_a));
            test_memory_layout(tx_b, G_N_ELEMENTS(tx_b), rx_b, G_N_ELEMENTS(rx_b));
            test_memory_layout(tx_c, G_N_ELEMENTS(tx_c), rx_c, G_N_ELEMENTS(rx_c));
            test_memory_ring();
            for (unsigned i = 0; i < 3; i++) {
                test_memory_cycle(i);
            }
            for (unsigned i = 0; i < 6; i++) {
                test_writeback(i);
            }
            test_late_writeback(false);
            test_late_writeback(true);
            test_reset();
        }
    }
    CHECK(live_walk_tables == 0);
    printf("PASS ESP GDMA: %u always-on checks; bounded mock I/O\n", checks);
    return 0;
}
