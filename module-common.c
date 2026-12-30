#include "qemu/osdep.h"
#ifdef QEMU_DEVICE_MODULE_HOST_HEADER
#include QEMU_DEVICE_MODULE_HOST_HEADER
#endif
#include "qemu/module.h"

#ifdef QEMU_DEVICE_MODULE_HOST_HEADER
__declspec(dllexport)
const QemuDeviceModuleInfo *qemu_device_module_info(void)
{
    static const char *const types[] = { QEMU_DEVICE_MODULE_TYPES };
    static const QemuDeviceModuleInfo info = {
        .version = QEMU_DEVICE_MODULE_VERSION,
        .size = sizeof(QemuDeviceModuleInfo),
        .pointer_bits = sizeof(void *) * 8,
        .type_count = G_N_ELEMENTS(types),
        .host_sha256 = QEMU_DEVICE_MODULE_HOST_SHA256,
        .target = QEMU_DEVICE_MODULE_TARGET,
        .name = QEMU_DEVICE_MODULE_NAME,
        .types = types,
    };

    return &info;
}

/* Explicit exports disable MinGW's otherwise broad DLL auto-export behavior. */
__declspec(dllexport) void qemu_module_dummy(void);
__declspec(dllexport) void DSO_STAMP_FUN(void);
#endif

void qemu_module_dummy(void)
{
}

void DSO_STAMP_FUN(void)
{
}
