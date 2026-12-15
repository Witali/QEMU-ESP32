#pragma once

#include "audio/audio.h"
#include "hw/sysbus.h"
#include "qemu/timer.h"
#include "qom/object.h"

#define TYPE_ESP32_I2S_DAC "esp32.i2s-dac"
OBJECT_DECLARE_SIMPLE_TYPE(Esp32I2sDacState, ESP32_I2S_DAC)

#define ESP32_I2S_DAC_AUDIO_BUFFER_BYTES 65536
#define ESP32_I2S_DAC_FIFO_MAX_SAMPLES 128

struct Esp32I2sDacState {
    SysBusDevice parent_obj;

    MemoryRegion iomem;
    qemu_irq irq;
    QEMUSoundCard card;
    SWVoiceOut *voice;
    QEMUTimer *dma_timer;

    uint32_t regs[0x100 / sizeof(uint32_t)];
    uint32_t current_descriptor;
    uint32_t sample_rate;
    uint32_t volume;
    bool link_running;
    bool reset_held;
    bool descriptor_loaded;
    bool clock_running;
    int64_t sample_origin_ns;
    uint64_t sample_clock_index;
    uint32_t dma_control;
    uint32_t dma_buffer;
    uint32_t dma_length;
    uint32_t dma_position;
    uint32_t dma_next;

    /* 64 x 32-bit words: mode 1 expands each 16-bit mono input to a word. */
    uint8_t fifo_data[ESP32_I2S_DAC_FIFO_MAX_SAMPLES];
    uint32_t fifo_eof[ESP32_I2S_DAC_FIFO_MAX_SAMPLES];
    uint32_t fifo_read;
    uint32_t fifo_write;
    uint32_t fifo_count;
    uint32_t fifo_capacity;
    uint8_t last_dac_code;
    uint8_t last_code_valid;

    /* Read-only diagnostics. Totals span peripheral resets within one VM. */
    uint64_t converted_samples;
    uint64_t converted_total;
    uint64_t held_frames;
    uint64_t held_total;
    uint64_t fetched_total;
    uint64_t done_total;
    uint64_t eof_total;
    uint64_t teof_total;
    uint64_t voice_frames_total;
    uint64_t host_dropped_total;
    GChecksum *converted_checksum;

    uint8_t audio_buffer[ESP32_I2S_DAC_AUDIO_BUFFER_BYTES];
    uint32_t audio_read;
    uint32_t audio_write;
    uint32_t audio_count;
};
