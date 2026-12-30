# Windows device module contract

## Route decision

Reuse Linux's internal QOM module interface. `TypeInfo` registers the same
`DeviceClass`, `I2CSlaveClass`, `SSIPeripheralClass` and `ChardevClass` as the
built-in source. `type_init` under `BUILD_DSO` queues a constructor through
`register_dso_module_init`; the host validates the DLL before running that queue.
Normal properties, realize/unrealize, reset, IRQ, migration and frontend callbacks
remain unchanged. A separate stable device ABI and duplicate protocol adapters
would add conversions without serving the requested same-fork rebuild workflow.

Linux also has `module_obj`, dependency/architecture/options annotations, generated
modinfo and on-demand lookup. This delivery uses explicit startup loading instead
of enabling all native Windows modules. The existing `--enable-modules` Windows
guard remains: other QEMU modules are outside this port's tested scope.

MinGW must resolve both functions and data (for example qdev property descriptors
and replay state). TCG plugin delay-import libraries do not cover that contract.
Opt-in host EXEs export symbols; a PE export reader generates an ordinary import
library with DATA entries for non-executable sections, bound to the exact EXE
basename. Each target gets its own DLLs. No DLL imports another device DLL.

The upstream CONFIG_STAMP hashes version, package version and configure only.
It does not establish header/layout/toolchain compatibility. New DLL bootstrap
metadata binds to the SHA256 of the exact linked host EXE, plus metadata schema,
size, pointer width, module name and declared types. Build paired host/modules
from one configured tree/toolchain; changed shared headers/configuration require
rebuilding the paired set. A module implementation change with compatible public
inputs need not relink or alter the EXE. This is not cross-version ABI stability.

## Inventory and unchanged contracts

| Delivery group | Existing source and contract | Reset / state / ownership |
| --- | --- | --- |
| PCF | hw/gpio/pcf8574.c and pcf8575.c; I2CSlave, per-instance address, GPIO, PCF8574 nINT | Original reset/VMState; PCF8575 commits byte pairs, restarts port zero on address phase; PCF8574 retains its distinct semantics |
| Displays | hw/display/st7789.c; ST7789 and ILI9341 SSI types, CS/DC/reset/backlight/brightness, byte and bulk callbacks | Original framebuffer, MADCTL/RGB565/RGB666, panel crop/rotation, UI controls and input handlers; original VMState/unrealize |
| H4 fixtures | chardev/char-bt-test.c and five bt-test protocol/profile files | Existing bounded queues, host credits, reset hook, migration blocker, entropy binding and logging/replay admission; synthetic profiles only |

No new timers, threads, wall-clock behavior, SoC MMIO, controller changes or
physical device I/O are introduced. The existing esp-spi-module/esp-i2c-module
and machine wiring instantiate the same model names and apply the same typed
properties. Existing model source is compiled directly, without protocol copies.

Bus topology is independent of the DLL provider. Multiple I2C instances use
separate addresses on the same bus. SPI instances may share a controller with
separate CS lines; ordered shift-register chains need serial propagation and
their own latch semantics. The current SSI bus sends MOSI to its children and
combines replies; that does not implement an HC595 chain. The planned SPI stage
will model such a bounded chain directly as a composite external QOM device,
using normal properties and bulk callbacks. No extra device ABI or per-byte
host translation layer is needed. No HC595 implementation or chain acceptance
is claimed by the PCF milestone.

Physical pin wiring is separate from runtime mux selection. The host's existing
IO_MUX/GPIO matrix owns the live signal source, direction and level. Switching
GPIO/SPI modes must retain the external device and its shift/transaction state.
Later SPI work must connect edge-driven GPIO bit-bang and accelerated SSI/bulk
paths to that same state, with a defined handoff and no duplicate clocks, pin
polling or DLL reload. Existing SSI socket code already checks live GPIO-matrix
routing; a complete GPIO bit-bang path and mode-transition acceptance remain
pending. Any shared interface change remains a separately reviewed core change.

## Build selection and configuration

`windows_device_modules` defaults off; ordinary builds retain all existing
built-ins. The first milestone's opt-in Windows build removes only the PCF
delivery group from the EXE and builds an independently named per-target DLL.
Display and H4 sources remain built in until the PCF result is collected.
Dependencies
use the same shared GLib/pixman/CRT libraries as the host; static host dependency
selection is rejected in this mode. Installed/pinned runtimes are never changed.

`-device-module file=ABSOLUTE_PATH[,enabled=on|off]` selects trusted native code.
All entries are parsed before loading; disabled entries perform no DLL I/O.
Instances use existing `-device`, `-chardev`, machine options or ESP socket
properties. Instance IDs, addresses, CS/pins and model properties remain their
existing owners' responsibility; unknown settings still fail normally.

## Startup and failure lifecycle

Load after CLI/config parsing and before help/model enumeration, machine and
chardev creation. Use UTF16 LoadLibraryExW with DLL_LOAD_DIR and SYSTEM32 lookup,
requiring absolute paths, so dependencies do not come from the working directory.
Validate metadata/schema/size/pointer width/host digest, module and type identity,
duplicates and QOM-only constructor kinds before invoking any queued init.
OS loader bitness/import errors are reported explicitly. A pre-init failure
discards queued constructor records and closes the failed library. Successful
libraries stay loaded until process exit, including failed realization, teardown
and atexit callbacks. No unload or hot registration interface is exposed.

## Reviewed change boundary and validation map

Primary owner accepted this source contract on 2026-12-30 in local review
`windows-device-dll-phase1-contract-review-20261230.json`
(SHA256 `383f396bb5db05c0be62d202b46b3ef4b7ce8daf0a42420c441777c2b2700427`)
and its scope supplement. The ten requirements DLL-GRAPH/INCREMENTAL/PAIR/DATA/
INIT/FAIL/PATH/SETTINGS/OBSERVATION/DEFAULT-01 bind implementation and acceptance.
This source review does not release execution families. Allowed shared files: meson.build,
meson_options.txt and generated build options; util/module.c, include/qemu/module.h,
module-common.c, system/vl.c, qemu-options.hx; the three delivery-group Meson
sourcesets, plus isolated util/windows-device-module.c, its guarded util/meson.build
entry and small always-on constructor queue helpers. New helper, tests and usage docs remain in this worktree. No primary
checkout/index or runtime installation writes.

Native acceptance must cover real PE exports/imports (including data), startup
enabled/disabled/duplicates/mismatch/missing entry/invalid settings, two instances,
partial I2C and GPIO, byte/bulk SPI and panel screenshots, H4 byte/profile fixtures,
reset, failed realization and natural output/process closure. Repeat assertion
sensitive gates with NDEBUG. Run unchanged relevant ESP32/C3/S3 compatibility
families; add ESP8266 if source scope reaches its shared runtime. Freeze finite
source/tool/input/output families and resource headroom with the primary owner
before heavy work. Preserve first negatives. Measure matched DLL and built-in
incremental compilation/link time and verify EXE bytes stay unchanged.
