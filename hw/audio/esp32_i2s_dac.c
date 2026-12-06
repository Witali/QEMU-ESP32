/*
 * ESP32 I2S0 TX DMA and built-in DAC output.
 *
 * This implements the register and descriptor subset used by the ESP-IDF
 * dac_continuous driver.  GPIO26 is DAC channel 1 on the physical
 * ESP32-2432S028 board; the I2S DMA stream contains unsigned 8-bit samples in
 * the high byte of each 16-bit word.
 */

#include "qemu/osdep.h"
#include "audio/audio.h"
#include "exec/address-spaces.h"
#include "hw/audio/esp32_i2s_dac.h"
#include "hw/irq.h"
#include "hw/qdev-properties.h"
#include "qapi/error.h"
#include "qemu/bitops.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "qemu/timer.h"

#define I2S_CONF_REG               0x08
#define I2S_INT_RAW_REG            0x0c
#define I2S_INT_ST_REG             0x10
#define I2S_INT_ENA_REG            0x14
#define I2S_INT_CLR_REG            0x18
#define I2S_OUT_LINK_REG           0x30
#define I2S_OUT_EOF_DES_ADDR_REG   0x38
#define I2S_FIFO_CONF_REG          0x20
#define I2S_LC_CONF_REG            0x60

#define I2S_CONF_TX_RESET          BIT(0)
#define I2S_CONF_TX_FIFO_RESET     BIT(2)
#define I2S_CONF_TX_START          BIT(4)
#define I2S_INT_TX_REMPTY          BIT(5)
#define I2S_INT_OUT_DONE           BIT(11)
#define I2S_INT_OUT_EOF            BIT(12)
#define I2S_INT_OUT_DSCR_ERR       BIT(14)
#define I2S_INT_OUT_TOTAL_EOF      BIT(16)
#define I2S_OUT_LINK_ADDR_MASK     0x000fffffU
#define I2S_OUT_LINK_STOP          BIT(28)
#define I2S_OUT_LINK_START         BIT(29)
#define I2S_OUT_LINK_PARK          BIT(31)
#define I2S_LC_OUT_RESET           BIT(1)
#define I2S_LC_OUT_AUTO_WRBACK     BIT(6)
#define I2S_LC_OUT_EOF_MODE        BIT(8)
#define I2S_LC_CHECK_OWNER         BIT(12)

#define DMA_DESCRIPTOR_PREFIX      0x3ff00000U
#define DMA_DESCRIPTOR_MAX_BYTES   4092U
#define DMA_DESCRIPTOR_SIZE_MASK   0x00000fffU
#define DMA_DESCRIPTOR_LENGTH_MASK 0x00fff000U
#define DMA_DESCRIPTOR_LENGTH_SHIFT 12
#define DMA_DESCRIPTOR_OWNER       BIT(31)
#define DMA_DESCRIPTOR_EOF         BIT(30)

static void esp32_i2s_dac_update_irq(Esp32I2sDacState *s)
{
    const uint32_t status =
        s->regs[I2S_INT_RAW_REG / 4] & s->regs[I2S_INT_ENA_REG / 4];
    qemu_set_irq(s->irq, status != 0);
}

static void esp32_i2s_dac_set_active(Esp32I2sDacState *s, bool active)
{
    if (s->voice) {
        AUD_set_active_out(s->voice, active);
    }
}

static void esp32_i2s_dac_stop(Esp32I2sDacState *s)
{
    s->link_running = false;
    s->current_descriptor = 0;
    s->descriptor_loaded = false;
    s->regs[I2S_OUT_LINK_REG / 4] |= I2S_OUT_LINK_PARK;
    /* Link exhaustion does not empty the TX FIFO or change the DAC latch. */
}

static void esp32_i2s_dac_push_sample(Esp32I2sDacState *s, uint8_t sample)
{
    if (s->audio_count == ESP32_I2S_DAC_AUDIO_BUFFER_BYTES) {
        s->audio_read =
            (s->audio_read + 1) % ESP32_I2S_DAC_AUDIO_BUFFER_BYTES;
        --s->audio_count;
        ++s->host_dropped_total;
    }
    s->audio_buffer[s->audio_write] = sample;
    s->audio_write =
        (s->audio_write + 1) % ESP32_I2S_DAC_AUDIO_BUFFER_BYTES;
    ++s->audio_count;
}

static void esp32_i2s_dac_push_hold(Esp32I2sDacState *s, uint64_t frames)
{
    /* A long virtual-clock step need not loop over discarded host staging. */
    if (frames >= ESP32_I2S_DAC_AUDIO_BUFFER_BYTES) {
        s->host_dropped_total += s->audio_count + frames -
            ESP32_I2S_DAC_AUDIO_BUFFER_BYTES;
        memset(s->audio_buffer, s->last_dac_code, sizeof(s->audio_buffer));
        s->audio_read = s->audio_write = 0;
        s->audio_count = ESP32_I2S_DAC_AUDIO_BUFFER_BYTES;
        return;
    }
    for (uint64_t i = 0; i < frames; ++i) {
        esp32_i2s_dac_push_sample(s, s->last_dac_code);
    }
}

static void esp32_i2s_dac_eof(Esp32I2sDacState *s, uint32_t descriptor)
{
    s->regs[I2S_OUT_EOF_DES_ADDR_REG / 4] = descriptor;
    s->regs[I2S_INT_RAW_REG / 4] |= I2S_INT_OUT_EOF;
    ++s->eof_total;
}

static bool esp32_i2s_dac_load_descriptor(Esp32I2sDacState *s)
{
    uint32_t descriptor[3] = {0};

    cpu_physical_memory_read(
        s->current_descriptor, descriptor, sizeof(descriptor));
    uint32_t control = le32_to_cpu(descriptor[0]);
    const uint32_t buffer = le32_to_cpu(descriptor[1]);
    const uint32_t next = le32_to_cpu(descriptor[2]);
    const uint32_t capacity = control & DMA_DESCRIPTOR_SIZE_MASK;
    const uint32_t length =
        (control & DMA_DESCRIPTOR_LENGTH_MASK) >>
        DMA_DESCRIPTOR_LENGTH_SHIFT;

    if (!buffer || !length || (length & 1) || length > capacity ||
        length > DMA_DESCRIPTOR_MAX_BYTES ||
        ((s->regs[I2S_LC_CONF_REG / 4] & I2S_LC_CHECK_OWNER) &&
         !(control & DMA_DESCRIPTOR_OWNER))) {
        s->regs[I2S_INT_RAW_REG / 4] |= I2S_INT_OUT_DSCR_ERR;
        esp32_i2s_dac_stop(s);
        return false;
    }
    s->dma_control = control;
    s->dma_buffer = buffer;
    s->dma_length = length;
    s->dma_position = 0;
    s->dma_next = next;
    s->descriptor_loaded = true;
    return true;
}

static void esp32_i2s_dac_fill_fifo(Esp32I2sDacState *s)
{
    while (s->link_running && s->fifo_count < s->fifo_capacity) {
        uint8_t word[2];
        uint32_t slot = s->fifo_write;

        if (!s->descriptor_loaded && !esp32_i2s_dac_load_descriptor(s)) {
            break;
        }
        cpu_physical_memory_read(s->dma_buffer + s->dma_position, word, 2);
        s->fifo_data[slot] = word[1];
        s->fifo_eof[slot] = 0;
        s->fifo_write = (slot + 1) % ESP32_I2S_DAC_FIFO_MAX_SAMPLES;
        ++s->fifo_count;
        ++s->fetched_total;
        s->dma_position += 2;
        if (s->dma_position != s->dma_length) {
            continue;
        }

        /* The DMA buffer is reusable only after its data fit through the
         * bounded FIFO. This is not an acknowledgement-gated engine: raw
         * completion bits may coalesce while the FIFO continues draining.
         */
        if (s->regs[I2S_LC_CONF_REG / 4] & I2S_LC_OUT_AUTO_WRBACK) {
            uint32_t control = cpu_to_le32(s->dma_control & ~DMA_DESCRIPTOR_OWNER);
            cpu_physical_memory_write(s->current_descriptor, &control, sizeof(control));
        }
        s->regs[I2S_INT_RAW_REG / 4] |= I2S_INT_OUT_DONE;
        ++s->done_total;
        if (s->dma_control & DMA_DESCRIPTOR_EOF) {
            if (s->regs[I2S_LC_CONF_REG / 4] & I2S_LC_OUT_EOF_MODE) {
                s->fifo_eof[slot] = s->current_descriptor;
            } else {
                esp32_i2s_dac_eof(s, s->current_descriptor);
            }
        }
        s->descriptor_loaded = false;
        if (s->dma_next) {
            s->current_descriptor = s->dma_next;
        } else {
            s->regs[I2S_INT_RAW_REG / 4] |= I2S_INT_OUT_TOTAL_EOF;
            ++s->teof_total;
            esp32_i2s_dac_stop(s);
        }
    }
}

static int64_t esp32_i2s_dac_sample_time(Esp32I2sDacState *s, uint64_t index)
{
    /* Absolute rational sample phase, without per-descriptor rounding drift. */
    return s->sample_origin_ns + (index / s->sample_rate) * NANOSECONDS_PER_SECOND +
        ((index % s->sample_rate) * NANOSECONDS_PER_SECOND + s->sample_rate - 1) / s->sample_rate;
}

static void esp32_i2s_dac_schedule(Esp32I2sDacState *s)
{
    uint32_t steps;
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (!s->clock_running || s->reset_held) {
        timer_del(s->dma_timer);
        return;
    }
    if (!s->fifo_count && !s->link_running) {
        if (s->last_code_valid) {
            timer_mod(s->dma_timer, now + 10 * SCALE_MS);
        } else {
            timer_del(s->dma_timer);
        }
        return;
    }
    if (!s->fifo_count) {
        timer_mod(s->dma_timer, now + 1);
        return;
    }
    steps = s->fifo_count;
    if (s->link_running) {
        steps = s->descriptor_loaded ?
            MIN(steps, (s->dma_length - s->dma_position) / 2) : 1;
    }
    for (uint32_t i = 0; i < steps; ++i) {
        if (s->fifo_eof[(s->fifo_read + i) % ESP32_I2S_DAC_FIFO_MAX_SAMPLES]) {
            steps = i + 1;
            break;
        }
    }
    timer_mod(s->dma_timer, MAX(now + 1,
        esp32_i2s_dac_sample_time(s, s->sample_clock_index + MAX(steps, 1U))));
}

static void esp32_i2s_dac_advance(Esp32I2sDacState *s, int64_t now)
{
    uint64_t elapsed, target;
    uint8_t digest_data[ESP32_I2S_DAC_FIFO_MAX_SAMPLES];
    uint32_t digest_count = 0;

    if (!s->clock_running || s->reset_held || now < s->sample_origin_ns) {
        return;
    }
    elapsed = now - s->sample_origin_ns;
    target = (elapsed / NANOSECONDS_PER_SECOND) * s->sample_rate +
        (elapsed % NANOSECONDS_PER_SECOND) * s->sample_rate / NANOSECONDS_PER_SECOND;
    while (s->sample_clock_index < target) {
        uint32_t slot, eof_descriptor;
        uint8_t sample;

        if (!s->fifo_count) {
            esp32_i2s_dac_fill_fifo(s);
            if (!s->fifo_count) {
                uint64_t held = target - s->sample_clock_index;
                if (s->last_code_valid) {
                    s->held_frames += held;
                    s->held_total += held;
                    if (s->voice) {
                        esp32_i2s_dac_push_hold(s, held);
                    }
                }
                s->sample_clock_index = target;
                break;
            }
        }
        slot = s->fifo_read;
        sample = s->fifo_data[slot];
        eof_descriptor = s->fifo_eof[slot];
        s->fifo_read = (slot + 1) % ESP32_I2S_DAC_FIFO_MAX_SAMPLES;
        --s->fifo_count;
        ++s->sample_clock_index;
        ++s->converted_samples;
        ++s->converted_total;
        digest_data[digest_count++] = sample;
        if (digest_count == sizeof(digest_data)) {
            g_checksum_update(s->converted_checksum, digest_data, digest_count);
            digest_count = 0;
        }
        s->last_dac_code = sample;
        s->last_code_valid = 1;
        if (s->voice) {
            esp32_i2s_dac_push_sample(s, sample);
        }
        if (eof_descriptor) {
            esp32_i2s_dac_eof(s, eof_descriptor);
        }
        esp32_i2s_dac_fill_fifo(s);
        if (!s->fifo_count) {
            s->regs[I2S_INT_RAW_REG / 4] |= I2S_INT_TX_REMPTY;
        }
    }
    if (digest_count) {
        g_checksum_update(s->converted_checksum, digest_data, digest_count);
    }
    esp32_i2s_dac_update_irq(s);
    esp32_i2s_dac_schedule(s);
}

static void esp32_i2s_dac_audio_callback(void *opaque, int free)
{
    Esp32I2sDacState *s = opaque;

    esp32_i2s_dac_advance(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    while (free > 0 && s->audio_count) {
        uint32_t contiguous = MIN(s->audio_count,
            ESP32_I2S_DAC_AUDIO_BUFFER_BYTES - s->audio_read);
        size_t written = AUD_write(s->voice, &s->audio_buffer[s->audio_read],
                                  MIN(contiguous, (uint32_t)free));
        if (!written) {
            break;
        }
        s->audio_read = (s->audio_read + written) % ESP32_I2S_DAC_AUDIO_BUFFER_BYTES;
        s->audio_count -= written;
        s->voice_frames_total += written;
        free -= written;
    }
    if (!s->clock_running && !s->audio_count) {
        esp32_i2s_dac_set_active(s, false);
    }
}

static void esp32_i2s_dac_dma_timer(void *opaque)
{
    Esp32I2sDacState *s = opaque;

    if (s->clock_running && !s->reset_held) {
        esp32_i2s_dac_fill_fifo(s);
        esp32_i2s_dac_advance(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    }
}

static uint64_t esp32_i2s_dac_read(void *opaque, hwaddr address,
                                   unsigned size)
{
    Esp32I2sDacState *s = opaque;

    if (address >= sizeof(s->regs)) {
        return 0;
    }
    esp32_i2s_dac_advance(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    if (address == I2S_INT_ST_REG) {
        return s->regs[I2S_INT_RAW_REG / 4] &
               s->regs[I2S_INT_ENA_REG / 4];
    }
    return s->regs[address / 4];
}

static void esp32_i2s_dac_write(void *opaque, hwaddr address,
                                uint64_t value, unsigned size)
{
    Esp32I2sDacState *s = opaque;
    const uint32_t val = value;
    const int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);

    if (s->reset_held || address >= sizeof(s->regs)) {
        return;
    }
    esp32_i2s_dac_advance(s, now);
    switch (address) {
    case I2S_INT_RAW_REG:
    case I2S_INT_ST_REG:
    case I2S_OUT_EOF_DES_ADDR_REG:
        break;
    case I2S_INT_ENA_REG:
        s->regs[address / 4] = val;
        esp32_i2s_dac_update_irq(s);
        break;
    case I2S_INT_CLR_REG:
        s->regs[I2S_INT_RAW_REG / 4] &= ~val;
        esp32_i2s_dac_update_irq(s);
        break;
    case I2S_CONF_REG:
        s->regs[address / 4] = val;
        if (val & I2S_CONF_TX_FIFO_RESET) {
            s->fifo_read = s->fifo_write = s->fifo_count = 0;
            memset(s->fifo_eof, 0, sizeof(s->fifo_eof));
        }
        if ((val & I2S_CONF_TX_RESET) ||
            !(val & I2S_CONF_TX_START)) {
            s->clock_running = false;
            esp32_i2s_dac_stop(s);
            timer_del(s->dma_timer);
            if (!s->audio_count) {
                esp32_i2s_dac_set_active(s, false);
            }
        } else if (!s->clock_running) {
            s->clock_running = true;
            s->sample_origin_ns = now;
            s->sample_clock_index = 0;
            esp32_i2s_dac_set_active(s, true);
        }
        esp32_i2s_dac_schedule(s);
        break;
    case I2S_FIFO_CONF_REG:
        s->regs[address / 4] = val;
        /* TX_FIFO_MOD=1 expands 16-bit mono data to one 32-bit FIFO word.
         * Mode 0 packs two 16-bit channel samples in each word. The built-in
         * DAC subset consumes the high byte of each 16-bit input word.
         */
        s->fifo_capacity = ((val >> 13) & 7) == 0 ? 128 : 64;
        break;
    case I2S_LC_CONF_REG:
        s->regs[address / 4] = val;
        if (val & I2S_LC_OUT_RESET) {
            esp32_i2s_dac_stop(s);
        }
        esp32_i2s_dac_schedule(s);
        break;
    case I2S_OUT_LINK_REG:
        /* START/STOP are commands, not persistent state. Leaving START
         * latched makes the driver's later read/modify/write STOP replay the
         * previous descriptor on channel recreation.
         */
        s->regs[address / 4] =
            (val & ~(I2S_OUT_LINK_PARK | I2S_OUT_LINK_START |
                     I2S_OUT_LINK_STOP)) |
            (s->link_running ? 0 : I2S_OUT_LINK_PARK);
        if (val & I2S_OUT_LINK_STOP) {
            esp32_i2s_dac_stop(s);
        } else if (val & I2S_OUT_LINK_START) {
            s->current_descriptor =
                DMA_DESCRIPTOR_PREFIX | (val & I2S_OUT_LINK_ADDR_MASK);
            s->link_running = true;
            s->descriptor_loaded = false;
            s->regs[address / 4] &= ~I2S_OUT_LINK_PARK;
            if (s->clock_running) {
                esp32_i2s_dac_set_active(s, true);
            }
        }
        esp32_i2s_dac_schedule(s);
        break;
    default:
        s->regs[address / 4] = val;
        break;
    }
}

static const MemoryRegionOps esp32_i2s_dac_ops = {
    .read = esp32_i2s_dac_read,
    .write = esp32_i2s_dac_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .impl = {
        .min_access_size = 4,
        .max_access_size = 4,
    },
};

static void esp32_i2s_dac_reset(DeviceState *dev)
{
    Esp32I2sDacState *s = ESP32_I2S_DAC(dev);

    esp32_i2s_dac_advance(s, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
    s->reset_held = false;
    timer_del(s->dma_timer);
    s->clock_running = false;
    s->sample_origin_ns = 0;
    s->sample_clock_index = 0;
    s->fifo_read = s->fifo_write = s->fifo_count = 0;
    s->fifo_capacity = ESP32_I2S_DAC_FIFO_MAX_SAMPLES;
    memset(s->fifo_data, 0, sizeof(s->fifo_data));
    memset(s->fifo_eof, 0, sizeof(s->fifo_eof));
    s->dma_control = s->dma_buffer = s->dma_length = 0;
    s->dma_position = s->dma_next = 0;
    s->last_dac_code = s->last_code_valid = 0;
    s->converted_samples = s->held_frames = 0;
    esp32_i2s_dac_stop(s);
    /* The FIFO contains future conversions and was discarded above. Host
     * staging contains only output that already happened in virtual time;
     * let that past timeline drain, including across a peripheral reset.
     */
    esp32_i2s_dac_set_active(s, s->audio_count != 0);
    memset(s->regs, 0, sizeof(s->regs));
    s->regs[I2S_OUT_LINK_REG / 4] = I2S_OUT_LINK_PARK;
    esp32_i2s_dac_update_irq(s);
}

static void esp32_i2s_dac_reset_input(void *opaque, int line, int level)
{
    Esp32I2sDacState *s = opaque;

    if (level) {
        esp32_i2s_dac_reset(DEVICE(s));
    }
    s->reset_held = level != 0;
}

static void esp32_i2s_dac_realize(DeviceState *dev, Error **errp)
{
    Esp32I2sDacState *s = ESP32_I2S_DAC(dev);
    const struct audsettings settings = {
        s->sample_rate, 1, AUDIO_FORMAT_U8, 0
    };

    if (!s->sample_rate || s->sample_rate > 96000) {
        error_setg(errp, "ESP32 DAC sample-rate must be 1..96000 Hz");
        return;
    }
    if (s->volume > 100) {
        error_setg(errp, "ESP32 DAC volume must be 0..100");
        return;
    }
    if (s->card.state) {
        if (!AUD_register_card("esp32-dac", &s->card, errp)) {
            return;
        }
        s->voice = AUD_open_out(
            &s->card, NULL, "esp32-dac-gpio26", s,
            esp32_i2s_dac_audio_callback,
            (struct audsettings *)&settings);
        if (!s->voice) {
            error_setg(errp, "Could not open ESP32 DAC audio output");
            AUD_remove_card(&s->card);
            return;
        }
        const uint8_t gain = (uint8_t)((s->volume * 255U + 50U) / 100U);
        AUD_set_volume_out(s->voice, s->volume == 0, gain, gain);
    }
}

static void esp32_i2s_dac_unrealize(DeviceState *dev)
{
    Esp32I2sDacState *s = ESP32_I2S_DAC(dev);

    timer_del(s->dma_timer);
    if (s->voice) {
        AUD_close_out(&s->card, s->voice);
        s->voice = NULL;
    }
    if (s->card.state) {
        AUD_remove_card(&s->card);
    }
}

static char *esp32_i2s_dac_conversion_hash(Object *obj, Error **errp)
{
    Esp32I2sDacState *s = ESP32_I2S_DAC(obj);
    GChecksum *copy = g_checksum_copy(s->converted_checksum);
    char *result = g_strdup(g_checksum_get_string(copy));

    g_checksum_free(copy);
    return result;
}

static void esp32_i2s_dac_finalize(Object *obj)
{
    Esp32I2sDacState *s = ESP32_I2S_DAC(obj);

    timer_free(s->dma_timer);
    g_checksum_free(s->converted_checksum);
}

static void esp32_i2s_dac_init(Object *obj)
{
    Esp32I2sDacState *s = ESP32_I2S_DAC(obj);
    SysBusDevice *sbd = SYS_BUS_DEVICE(obj);

    memory_region_init_io(
        &s->iomem, obj, &esp32_i2s_dac_ops, s, TYPE_ESP32_I2S_DAC, 0x1000);
    sysbus_init_mmio(sbd, &s->iomem);
    sysbus_init_irq(sbd, &s->irq);
    qdev_init_gpio_in_named(DEVICE(s), esp32_i2s_dac_reset_input,
                           "peripheral-reset", 1);
    s->dma_timer = timer_new_ns(
        QEMU_CLOCK_VIRTUAL, esp32_i2s_dac_dma_timer, s);
    s->fifo_capacity = ESP32_I2S_DAC_FIFO_MAX_SAMPLES;
    s->converted_checksum = g_checksum_new(G_CHECKSUM_SHA256);
    object_property_add_str(obj, "converted-pcm-sha256-total",
                            esp32_i2s_dac_conversion_hash, NULL);

    /* Observational counters, not emulated hardware registers. Lifetime
     * totals deliberately survive a guest peripheral reset or recreation.
     */
#define DIAG64(name, field) \
    object_property_add_uint64_ptr(obj, name, &s->field, OBJ_PROP_FLAG_READ)
#define DIAG32(name, field) \
    object_property_add_uint32_ptr(obj, name, &s->field, OBJ_PROP_FLAG_READ)
#define DIAG8(name, field) \
    object_property_add_uint8_ptr(obj, name, &s->field, OBJ_PROP_FLAG_READ)
    DIAG64("converted-samples", converted_samples);
    DIAG64("converted-samples-total", converted_total);
    DIAG64("held-frames", held_frames);
    DIAG64("held-frames-total", held_total);
    DIAG64("fetched-samples-total", fetched_total);
    DIAG64("done-events-total", done_total);
    DIAG64("eof-events-total", eof_total);
    DIAG64("teof-events-total", teof_total);
    DIAG64("voice-input-frames-total", voice_frames_total);
    DIAG64("host-dropped-frames-total", host_dropped_total);
    DIAG32("fifo-samples", fifo_count);
    DIAG32("fifo-capacity", fifo_capacity);
    DIAG8("last-dac-code", last_dac_code);
    DIAG8("last-code-valid", last_code_valid);
#undef DIAG64
#undef DIAG32
#undef DIAG8
}

static Property esp32_i2s_dac_properties[] = {
    DEFINE_AUDIO_PROPERTIES(Esp32I2sDacState, card),
    DEFINE_PROP_UINT32("sample-rate", Esp32I2sDacState, sample_rate, 8000),
    DEFINE_PROP_UINT32("volume", Esp32I2sDacState, volume, 70),
    DEFINE_PROP_END_OF_LIST(),
};

static void esp32_i2s_dac_class_init(ObjectClass *klass, void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);

    dc->realize = esp32_i2s_dac_realize;
    dc->unrealize = esp32_i2s_dac_unrealize;
    device_class_set_legacy_reset(dc, esp32_i2s_dac_reset);
    set_bit(DEVICE_CATEGORY_SOUND, dc->categories);
    device_class_set_props(dc, esp32_i2s_dac_properties);
}

static const TypeInfo esp32_i2s_dac_info = {
    .name = TYPE_ESP32_I2S_DAC,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(Esp32I2sDacState),
    .instance_init = esp32_i2s_dac_init,
    .instance_finalize = esp32_i2s_dac_finalize,
    .class_init = esp32_i2s_dac_class_init,
};

static void esp32_i2s_dac_register_types(void)
{
    type_register_static(&esp32_i2s_dac_info);
}

type_init(esp32_i2s_dac_register_types)
