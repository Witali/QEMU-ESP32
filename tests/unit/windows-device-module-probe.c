/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Small PE function/DATA import and queued-constructor feasibility probe.
 * This is not a substitute for the real QEMU loader/model acceptance tests.
 */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "qemu/windows-device-module.h"

#ifdef PROBE_DLL
#include "probe-host.h"

extern int probe_data;
extern int probe_add(int value);
extern void probe_register(void (*callback)(void), unsigned kind);
extern void probe_unloaded(void);
static int *const bound_data = &probe_data;

static void initialize(void)
{
    /* Both the function and direct data import must reach the host instance. */
    if (probe_add(2) == 19 && probe_data == 17 && *bound_data == 17) {
        *bound_data = 23;
    }
}

static void __attribute__((constructor)) enter(void)
{
    probe_register(initialize, PROBE_KIND);
}

static void __attribute__((destructor)) leave(void)
{
    probe_unloaded();
}

#ifndef PROBE_NO_ENTRY
__declspec(dllexport)
const QemuDeviceModuleInfo *qemu_device_module_info(void)
{
    static const char *const types[] = { "probe-device" };
    static const QemuDeviceModuleInfo info = {
        .version = PROBE_VERSION,
        .size = sizeof(QemuDeviceModuleInfo),
        .pointer_bits = sizeof(void *) * 8,
        .type_count = 1,
        .host_sha256 = QEMU_DEVICE_MODULE_HOST_SHA256,
        .target = "probe",
        .name = "probe",
        .types = types,
    };

    return &info;
}
#endif

#else

__declspec(dllexport) int probe_data = 17;
static void (*queued)(void);
static unsigned kind, entries, unloaded;

__declspec(dllexport) int probe_add(int value)
{
    return probe_data + value;
}

__declspec(dllexport) void probe_register(void (*callback)(void), unsigned value)
{
    entries++;
    queued = callback;
    kind = value;
}

__declspec(dllexport) void probe_unloaded(void)
{
    unloaded++;
}

int main(int argc, char **argv)
{
    wchar_t path[32768];
    HMODULE library;
    const QemuDeviceModuleInfo *(*query)(void);
    const QemuDeviceModuleInfo *info;
    int accepted = 0;

    if (argc != 4) {
        return 2;
    }
    if (!strcmp(argv[3], "disabled")) {
        puts("disabled entries=0 initialized=0");
        return 0;
    }
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, argv[1], -1,
                             path, 32768)) {
        return 3;
    }
    library = LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR |
                            LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!library) {
        fprintf(stderr, "load failed: %lu\n", GetLastError());
        return 4;
    }
    query = (void *)GetProcAddress(library, "qemu_device_module_info");
    info = query ? query() : NULL;
    if (info && info->version == 1 && info->size == sizeof(*info) &&
        info->pointer_bits == sizeof(void *) * 8 &&
        !strcmp(info->host_sha256, argv[2]) && !strcmp(info->target, "probe") &&
        entries == 1 && queued && kind == 1) {
        accepted = 1;
    }
    if (accepted) {
        queued();
        queued = NULL;
        if (probe_data != 23 || unloaded) {
            return 5;
        }
        puts("accepted entries=1 initialized=1 function-and-data=ok resident=1");
        /* Successful code remains resident through process exit. */
        return strcmp(argv[3], "valid") ? 6 : 0;
    }
    queued = NULL;
    if (!FreeLibrary(library) || unloaded != 1 || entries != 1 ||
        probe_data != 17) {
        return 7;
    }
    puts("rejected entries=1 initialized=0 queue=empty unloaded=1 data=unchanged");
    return strcmp(argv[3], "invalid") ? 8 : 0;
}
#endif
