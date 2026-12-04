/* Synthetic SDSPI/FatFS timing fixture. No Wi-Fi, Flash backups or game data. */
#include <stdio.h>
#include <string.h>
#include "driver/spi_master.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "psa/crypto.h"

static uint8_t buffer[512] __attribute__((aligned(4)));
static int64_t measurements[2][128];

static void check_sector(unsigned sector)
{
    for (unsigned i = 0; i < sizeof(buffer); ++i) {
        assert(buffer[i] == (uint8_t)(i * 73 + sector * 17 + 29));
    }
}

static void run_at_clock(sdmmc_card_t *card, unsigned khz)
{
    /* Force a controller frequency AFTER normal card negotiation. 40/80 MHz
     * here qualify emulator timing only, never physical card capability. */
    ESP_ERROR_CHECK(card->host.set_card_clk(card->host.slot, khz));
    int actual_khz = 0;
    ESP_ERROR_CHECK(card->host.get_real_freq(card->host.slot, &actual_khz));
    assert(actual_khz == khz);
    printf("SDSPI_CLOCK khz=%u forced_model_only=%u\n", khz, khz > 20000);
    FILE *file = fopen("/sd/TIMING.BIN", "rb");
    assert(file);
    psa_hash_operation_t hash = PSA_HASH_OPERATION_INIT;
    uint8_t digest[32];
    assert(psa_crypto_init() == PSA_SUCCESS);
    assert(psa_hash_setup(&hash, PSA_ALG_SHA_256) == PSA_SUCCESS);
    for (unsigned sector = 0; sector < 128; ++sector) {
        assert(fread(buffer, 1, sizeof(buffer), file) == sizeof(buffer));
        check_sector(sector);
        assert(psa_hash_update(&hash, buffer, sizeof(buffer)) == PSA_SUCCESS);
    }
    assert(fgetc(file) == EOF);
    size_t digest_length = 0;
    assert(psa_hash_finish(&hash, digest, sizeof(digest), &digest_length) == PSA_SUCCESS);
    assert(digest_length == sizeof(digest));
    fclose(file);
    printf("FAT_SHA256 %u ", khz);
    for (unsigned i = 0; i < sizeof(digest); ++i) {
        printf("%02x", digest[i]);
    }
    printf("\n");
    /* Raw single-sector operations isolate SD protocol from FatFS caching.
     * The SPI DMA driver uses interrupt completion; polling token transfers
     * must also make progress while the QEMU virtual timer is pending. */
    for (unsigned mode = 0; mode < 2; ++mode) {
        for (unsigned i = 0; i < 128; ++i) {
            unsigned sector = mode ? (i * 37 + 19) % 128 : i;
            int64_t start = esp_timer_get_time();
            ESP_ERROR_CHECK(sdmmc_read_sectors(card, buffer, 289 + sector, 1));
            measurements[mode][i] = esp_timer_get_time() - start;
            check_sector(sector);
        }
    }
    /* Print only after measurement to avoid UART changing the measured path. */
    for (unsigned mode = 0; mode < 2; ++mode) {
        for (unsigned i = 0; i < 128; ++i) {
            printf("SDSPI_SAMPLE %u %s %u %lld\n", khz, mode ? "random" : "sequential",
                   i, (long long)measurements[mode][i]);
        }
    }
    printf("SDSPI_FREQ_PASS %u\n", khz);
    fflush(stdout);
}

void app_main(void)
{
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI3_HOST;
    host.max_freq_khz = 20000;
    spi_bus_config_t bus = {
        .mosi_io_num = 23, .miso_io_num = 19, .sclk_io_num = 18,
        .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 4096,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO));
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.host_id = SPI3_HOST;
    slot.gpio_cs = 5;
    esp_vfs_fat_mount_config_t mount = {
        .format_if_mount_failed = false, .max_files = 2,
        .allocation_unit_size = 512,
    };
    sdmmc_card_t *card = NULL;
    ESP_ERROR_CHECK(esp_vfs_fat_sdspi_mount("/sd", &host, &slot, &mount, &card));
    static const unsigned frequencies[] = {10000, 20000, 40000, 80000};
    for (unsigned i = 0; i < sizeof(frequencies) / sizeof(frequencies[0]); ++i) {
        run_at_clock(card, frequencies[i]);
    }
    printf("SDSPI_PASS bytes=262144 sectors=1024\n");
    fflush(stdout);
}
