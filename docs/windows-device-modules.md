# Windows external device DLLs

This opt-in build reuses QEMU's existing QOM models in startup-loaded DLLs.
PCF8574/PCF8575 share a provider; SSD1306 has a separate provider. Ordinary
builds keep these models built in. Other displays and Bluetooth remain built in.

For chip-specific pin selection and later GPIO/SPI mode changes, use the
[ESP pin capability tables](esp-pin-capabilities.md). They distinguish documented
silicon/package limits from routes currently implemented by the emulator.

Use the fork's existing MinGW build environment and shared dependencies. Do not
use `--static` with this mode. Configure a separate local build, for example:

```sh
mkdir -p .build/device-dll
cd .build/device-dll
../../configure --target-list=xtensa-softmmu,riscv32-softmmu \
  --enable-windows-device-modules --with-pkgversion=local-device-core \
  --enable-pixman --disable-werror
ninja external-pcf-qemu-system-xtensa.dll
ninja external-ssd1306-qemu-system-xtensa.dll
```

That target first builds its paired host if needed. Once the host exists,
compatible PCF implementation edits can be rebuilt with the same single DLL
target. `ninja device-modules` builds all selected per-executable DLLs. No
installation or replacement of an existing runtime is needed.

This mode requires a fixed `--with-pkgversion` label for its configured core.
It keeps a tracked module edit from changing the generated core version header
through Git's dirty suffix. Ordinary builds retain their existing version rules.

Independent rebuilding is an acceptance requirement: a compatible device
implementation edit must compile and link its DLL without core compilation or
an EXE linker command. The fixed host's headers/generated configuration, import
library and bootstrap binding supply the build interface. A shared API/ABI
change requires a separately identified paired rebuild. The implementation plan
tracks the actual command/target ledger and EXE/DLL hashes; an unchanged EXE hash
alone is insufficient evidence.

The DLL implementation archive does not select the executable's symbols.
Modules use the exports already present in their paired host import library;
using a host symbol that is absent requires an explicit paired core build.

Load the DLL using its absolute Windows path, then use the existing instance
options. For example, from a Windows shell with the build dependencies available:

```text
qemu-system-xtensa.exe -device-module file=C:/QEMU/build/external-pcf-qemu-system-xtensa.dll -M esp32,st7789=on,pcf8575-buttons=on
```

The existing machine wiring, PCF address options and display controls still
apply. To create independent instances on an exposed bus:

```text
qemu-system-xtensa.exe -device-module file=C:/QEMU/build/external-pcf-qemu-system-xtensa.dll -M esp32,modular=on -device pcf8574,id=buttons,bus=/i2c0/i2c,address=0x20 -device pcf8575,id=outputs,bus=/i2c0/i2c,address=0x21
```

Existing ESP I2C socket properties can provide bus/pin routing as before. Model
properties remain normal typed QOM properties; unknown settings are errors.
The PCF module is enabled separately from the instances it supplies.

The prepared startup address policy adds `a0/a1/a2=auto|on|off` to both PCFs,
`variant=auto|pcf8574|pcf8574a` to PCF8574, and `sa0=auto|on|off` to SSD1306.
An omitted address resolves from the chip base and selected straps. An explicit
address must be in that chip's legal set and agree with every specified strap;
explicit zero is an error. For example, `pcf8575,a0=on,a1=off,a2=on` resolves to
`0x25`. Equal effective addresses on one actual bus are errors; different buses
may reuse an address. ESP I2C sockets delegate the chip policy and reject a
conflicting explicit child/outer address. These startup source changes and
their tests are prepared; native current-tree acceptance is pending. See the
[policy inventory](i2c-address-policies.md) for exact ranges and remaining models.

The SSD1306 provider retains the existing `ssd1306` I2C model, display callbacks,
reset/VMState and geometry properties. For two OLED instances on one bus:

```text
qemu-system-xtensa.exe -device-module file=C:/QEMU/build/external-ssd1306-qemu-system-xtensa.dll -M esp32,modular=on -device ssd1306,id=oled0,bus=/i2c0/i2c,address=0x3c -device ssd1306,id=oled1,bus=/i2c0/i2c,address=0x3d
```

The normal SSD defaults are 128x64 pixels, column offset 0 and magnification 4.
The ordinary ESP32-C3 built-in panel keeps its 72x40/offset-28 configuration.
In module mode, supply the paired RISC-V SSD DLL when that machine creates its
default panel. The provider shares the host Pixman/GLib runtimes and introduces
no display thread. Its source conversion is prepared; pixel/current-tree/C3
runtime acceptance and the new address-validation contract remain pending.

`-device-module file=C:/unused/provider.dll,enabled=off` neither loads nor
inspects that file. In a DLL build, requesting a PCF model without an enabled
provider fails rather than silently selecting another implementation. A default
built-in build needs no `-device-module` option.

The DLL is trusted native code in the QEMU process. Windows native entry and
constructors run during loading; metadata validation happens before the queued
QOM type initializers. This is not a sandbox. Dependency lookup for the selected
DLL uses its own directory and Windows System32, without adding the working
directory or changing global DLL search settings. Successful libraries remain
loaded until process exit; hot replacement and unloading are unsupported.

Each DLL is bound to its exact paired executable, target and pointer width. Keep
the same configured source tree, public/generated headers, compiler and shared
dependencies for an independent implementation rebuild. Shared ABI/header/config
changes require rebuilding the paired set. Linux's ordinary build stamp alone
does not prove layout compatibility, and this interface is not a stable ABI
between QEMU versions. The startup checks run once per loaded provider, and the
EXE digest is cached for the startup batch; device I/O uses the original callbacks.

If loading fails, check the absolute path, native bitness, paired executable
name/build and dependency availability. Missing bootstrap metadata, target/build
mismatch and duplicate module/type registrations fail before queued QOM
initialization. Per-instance IDs, addresses and properties use the existing QEMU
error diagnostics. Keep logs and generated binaries local.

The existing PCF behavior suites accept an optional `--device-module PATH` so the
same byte/GPIO/reset/panel oracles can check the built-in and DLL variants. See
the [implementation plan](plans/WINDOWS_EXTERNAL_DEVICE_DLL.md) for collected
acceptance and build-turnaround evidence; preparation alone is not acceptance.
The [current-tree checkpoint](validation/windows-device-dll-current-tree.md)
records the latest configure-positive/unit-link-negative result and its
unexecuted test-dependency correction; SSD and new address runtime acceptance
remain pending.

`tools/test_windows_ssd1306_dll.py` prepares the same pixel oracle for built-in
and DLL hosts. It checks page/horizontal/vertical addressing, control and partial
command/data transactions, two instances, geometry/magnification, inversion,
remapping, power and reset. Its ESP32-C3 mode uses the C3 controller's distinct
opcodes and also checks the original 72x40 board panel. Required checks use
ordinary code; native SSD execution and the separate address-policy acceptance
remain pending.
