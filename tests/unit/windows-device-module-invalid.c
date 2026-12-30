/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Negative fixtures for the actual QEMU startup loader, built only by tests. */
#include "qemu/osdep.h"
#include QEMU_DEVICE_MODULE_HOST_HEADER
#include "qemu/module.h"

#ifndef TEST_MODULE_VERSION
#define TEST_MODULE_VERSION QEMU_DEVICE_MODULE_VERSION
#endif
#ifndef TEST_MODULE_SIZE
#define TEST_MODULE_SIZE sizeof(QemuDeviceModuleInfo)
#endif
#ifndef TEST_MODULE_BITS
#define TEST_MODULE_BITS (sizeof(void *) * 8)
#endif
#ifndef TEST_MODULE_TARGET
#define TEST_MODULE_TARGET QEMU_DEVICE_MODULE_TARGET
#endif
#ifndef TEST_MODULE_KIND
#define TEST_MODULE_KIND MODULE_INIT_QOM
#endif
#ifndef TEST_MODULE_TYPE
#define TEST_MODULE_TYPE "windows-device-module-negative-fixture"
#endif
#ifndef TEST_MODULE_NAME
#define TEST_MODULE_NAME "negative-fixture"
#endif
#ifndef TEST_MODULE_HOST_SHA256
#define TEST_MODULE_HOST_SHA256 QEMU_DEVICE_MODULE_HOST_SHA256
#endif

static void should_not_initialize(void)
{
    fputs("INVALID-FIXTURE-INITIALIZED\n", stderr);
}

static void __attribute__((constructor)) fixture_enter(void)
{
#ifndef TEST_MODULE_EMPTY_QUEUE
    register_dso_module_init(should_not_initialize, TEST_MODULE_KIND);
#endif
    fputs("INVALID-FIXTURE-ENTERED\n", stderr);
}

static void __attribute__((destructor)) fixture_leave(void)
{
    fputs("INVALID-FIXTURE-UNLOADED\n", stderr);
}

#ifndef TEST_MODULE_NO_ENTRY
__declspec(dllexport)
const QemuDeviceModuleInfo *qemu_device_module_info(void)
{
    static const char *const types[] = { TEST_MODULE_TYPE };
    static const QemuDeviceModuleInfo info = {
        .version = TEST_MODULE_VERSION,
        .size = TEST_MODULE_SIZE,
        .pointer_bits = TEST_MODULE_BITS,
        .type_count = G_N_ELEMENTS(types),
        .host_sha256 = TEST_MODULE_HOST_SHA256,
        .target = TEST_MODULE_TARGET,
        .name = TEST_MODULE_NAME,
        .types = types,
    };

    return &info;
}
#endif

#ifndef TEST_MODULE_NO_STAMP
__declspec(dllexport) void DSO_STAMP_FUN(void)
{
}
#endif
