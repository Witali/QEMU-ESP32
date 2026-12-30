/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Startup-only, paired-build QOM device modules for native Windows. */
#include "qemu/osdep.h"
#include "qemu/module.h"
#include "qapi/error.h"
#include "qom/object.h"

static GHashTable *device_modules;
static const char *device_module_arch;

void module_windows_device_set_arch(const char *arch)
{
    device_module_arch = arch;
}

static bool device_module_host_digest(char digest[65], Error **errp)
{
    static char cached_digest[65];
    g_autofree wchar_t *path = NULL;
    g_autoptr(GChecksum) checksum = NULL;
    uint8_t buffer[65536];
    FILE *file;
    size_t length;
    DWORD count;

    /* This API runs only in the serial startup loader, never in device I/O. */
    if (cached_digest[0]) {
        memcpy(digest, cached_digest, 65);
        return true;
    }
    path = g_new(wchar_t, 32768);
    checksum = g_checksum_new(G_CHECKSUM_SHA256);
    count = GetModuleFileNameW(NULL, path, 32768);

    if (!count || count >= 32768) {
        error_setg(errp, "Cannot locate the running device-module host");
        return false;
    }
    file = _wfopen(path, L"rb");
    if (!file) {
        error_setg_errno(errp, errno, "Cannot read the device-module host");
        return false;
    }
    while ((length = fread(buffer, 1, sizeof(buffer), file)) != 0) {
        g_checksum_update(checksum, buffer, length);
    }
    if (ferror(file)) {
        error_setg_errno(errp, errno ? errno : EIO, "Cannot hash the device-module host");
        if (fclose(file) != 0) {
            error_append_hint(errp, "Closing the host file also failed.\n");
        }
        return false;
    }
    if (fclose(file) != 0) {
        error_setg_errno(errp, errno, "Cannot close the device-module host");
        return false;
    }
    memcpy(cached_digest, g_checksum_get_string(checksum), 65);
    memcpy(digest, cached_digest, 65);
    return true;
}

static bool device_module_absolute_path(const char *path)
{
    /* A root-relative path (\foo.dll) still depends on the current drive. */
    return path && ((g_ascii_isalpha(path[0]) && path[1] == ':' &&
                     (path[2] == '/' || path[2] == '\\')) ||
                    g_str_has_prefix(path, "\\\\"));
}

static bool device_module_validate(const QemuDeviceModuleInfo *info,
                                   Error **errp)
{
    char digest[65];

    if (!info || info->version != QEMU_DEVICE_MODULE_VERSION ||
        info->size != sizeof(*info) || info->pointer_bits != sizeof(void *) * 8) {
        error_setg(errp, "Incompatible device-module metadata version, size or bitness");
        return false;
    }
    if (!info->target || !device_module_arch ||
        strcmp(info->target, device_module_arch)) {
        error_setg(errp, "Device module target does not match this QEMU executable");
        return false;
    }
    if (!info->host_sha256 || !device_module_host_digest(digest, errp)) {
        if (!info->host_sha256) {
            error_setg(errp, "Device module has no paired host digest");
        }
        return false;
    }
    if (strcmp(info->host_sha256, digest)) {
        error_setg(errp, "Device module was built for a different host executable; "
                   "rebuild the paired DLL for this QEMU build");
        return false;
    }
    if (!info->name || !info->name[0] || strlen(info->name) > 127 ||
        !info->types || !info->type_count || info->type_count > 32) {
        error_setg(errp, "Invalid device-module identity or type list");
        return false;
    }
    if (device_modules && g_hash_table_contains(device_modules, info->name)) {
        error_setg(errp, "Device module '%s' was selected more than once", info->name);
        return false;
    }
    for (unsigned i = 0; i < info->type_count; i++) {
        const char *name = info->types[i];

        if (!name || !name[0] || strlen(name) > 127) {
            error_setg(errp, "Invalid device-module QOM type name");
            return false;
        }
        if (object_class_by_name(name)) {
            error_setg(errp, "Device-module QOM type '%s' is already registered", name);
            return false;
        }
        for (unsigned j = 0; j < i; j++) {
            if (!strcmp(name, info->types[j])) {
                error_setg(errp, "Duplicate device-module QOM type '%s'", name);
                return false;
            }
        }
    }
    return true;
}

bool module_load_windows_device(const char *path, Error **errp)
{
    g_autofree gunichar2 *wide_path = NULL;
    const QemuDeviceModuleInfo *info;
    const QemuDeviceModuleInfo *(*query)(void);
    HMODULE library;

    if (!device_module_absolute_path(path)) {
        error_setg(errp, "Device-module file must be an absolute drive or UNC path");
        return false;
    }
    wide_path = g_utf8_to_utf16(path, -1, NULL, NULL, NULL);
    if (!wide_path) {
        error_setg(errp, "Device-module file is not valid UTF-8");
        return false;
    }
    library = LoadLibraryExW((wchar_t *)wide_path, NULL,
                            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR |
                            LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!library) {
        DWORD code = GetLastError();

        /* A failed DllMain can have queued constructor records before failing. */
        module_windows_device_discard();
        error_setg_win32(errp, code, "Cannot load device module '%s' "
                         "(check DLL bitness and paired host/dependency imports)", path);
        return false;
    }
    query = (void *)GetProcAddress(library, "qemu_device_module_info");
    if (!query) {
        error_setg(errp, "Device module has no qemu_device_module_info entry point");
        goto fail;
    }
    info = query();
    if (!device_module_validate(info, errp)) {
        goto fail;
    }
    {
        g_autofree char *stamp = g_strdup_printf("qemu_stamp_%s", info->host_sha256);

        if (!GetProcAddress(library, stamp)) {
            error_setg(errp, "Device module has no paired host build stamp");
            goto fail;
        }
    }
    if (!module_windows_device_init(errp)) {
        goto fail;
    }

    /* QOM registrations and atexit callbacks may outlive every device. */
    if (!device_modules) {
        device_modules = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    }
    g_hash_table_insert(device_modules, g_strdup(info->name), library);
    for (unsigned i = 0; i < info->type_count; i++) {
        if (!object_class_by_name(info->types[i])) {
            error_setg(errp, "Device module '%s' did not register declared type '%s'",
                       info->name, info->types[i]);
            /* Initialization is not reversible; keep code resident on error. */
            return false;
        }
    }
    return true;

fail:
    module_windows_device_discard();
    if (!FreeLibrary(library)) {
        error_append_hint(errp, "Releasing the rejected DLL failed (Windows error %lu).\n",
                          GetLastError());
    }
    return false;
}
