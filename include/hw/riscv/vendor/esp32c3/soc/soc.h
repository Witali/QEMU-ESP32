/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Project adapter; the manufacturer register headers beside this are unmodified. */
#ifndef QEMU_ESP32C3_REG_SOC_ADAPTER_H
#define QEMU_ESP32C3_REG_SOC_ADAPTER_H
#ifdef ESP32C3_REGISTER_GUEST
#include "../reg_base.h"
#ifndef BIT
#define BIT(n) (1U << (n))
#endif
#else
#include "hw/misc/esp32c3_reg.h"
#endif
#endif
