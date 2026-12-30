/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef QEMU_WINDOWS_DEVICE_MODULE_H
#define QEMU_WINDOWS_DEVICE_MODULE_H

#include <stdint.h>

/* Bootstrap metadata only. Model APIs remain QEMU's internal QOM contract.
 * All pointers are borrowed from the loaded DLL and valid until process exit.
 * Build paired host/modules with identical headers, config and toolchain.
 */
#define QEMU_DEVICE_MODULE_VERSION 1

typedef struct QemuDeviceModuleInfo {
    uint32_t version;
    uint32_t size;
    uint32_t pointer_bits;
    uint32_t type_count;
    const char *host_sha256;
    const char *target;
    const char *name;
    const char *const *types;
} QemuDeviceModuleInfo;

#endif
