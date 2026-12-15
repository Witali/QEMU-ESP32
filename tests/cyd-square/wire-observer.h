/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Private diagnostic build only. Observe one square panel's SPI input
 * before any window, coordinate, format or framebuffer code consumes it.
 * Recognize only complete 24-stripe MSB-first PowerManga frames. Never
 * persist raw transfers. No production machine property or guest hooks.
 */
static void square_wire_observe(bool dc, const uint8_t *tx, size_t len)
{
    static const uint8_t commands[] = { 0x2a, 0x2b, 0x2c };
    static unsigned phase, y, frame;
    static uint8_t rgb[240 * 240 * 3];

    if (!dc) {
        if (!tx || len != 1 || phase % 2 || tx[0] != commands[phase / 2]) {
            y = 0;
            phase = tx && len == 1 && tx[0] == 0x2a ? 1 : 0;
            return;
        }
        phase++;
        return;
    }
    if (tx && phase == 1 && len == 4 && !memcmp(tx, "\0\0\0\xef", 4)) {
        phase = 2;
        return;
    }
    if (tx && phase == 3 && len == 4) {
        if (tx[0] == 0 && tx[1] == 0) {
            y = 0;
        }
        if (!tx[0] && tx[1] == y && !tx[2] && tx[3] == y + 9) {
            phase = 4;
            return;
        }
    }
    if (tx && phase == 5 && len == 4800) {
        uint8_t *dst = rgb + y * 240 * 3;

        for (size_t i = 0; i < len; i += 2) {
            unsigned value = (tx[i] << 8) | tx[i + 1];

            *dst++ = (value >> 11) * 255 / 31;
            *dst++ = ((value >> 5) & 63) * 255 / 63;
            *dst++ = (value & 31) * 255 / 31;
        }
        y += 10;
        if (y == 240) {
            g_autofree char *hash = g_compute_checksum_for_data(
                G_CHECKSUM_SHA256, rgb, sizeof(rgb));

            fprintf(stderr, "CYD_WIRE_RGB %u %s\n", ++frame, hash);
            fflush(stderr);
            y = 0;
        }
    } else {
        y = 0;
    }
    phase = 0;
}
