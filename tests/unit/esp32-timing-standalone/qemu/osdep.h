/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Test-only include shim. It has no implementation, clock or guest hooks. */
#ifndef ESP32_TIMING_STANDALONE_OSDEP_H
#define ESP32_TIMING_STANDALONE_OSDEP_H
#if defined(ESP_PLATFORM) || defined(__XTENSA__)
#error "This include shim is for the standalone host accounting fixture only"
#endif
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#endif
