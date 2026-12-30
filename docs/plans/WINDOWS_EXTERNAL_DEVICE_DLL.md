# Windows DLL plugins for external devices

## Goal and ownership

Implement startup-loaded DLL models for external devices in the Windows QEMU
fork. Modules must build independently, support explicit enable/disable and
per-instance settings, and preserve the existing built-in device workflows.
The user explicitly requested implementation in a separate chat and worktree,
with a detailed plan that is followed throughout the work.

Branch: `codex/windows-device-dll`.
Worktree: `.worktree/windows-device-dll` under the primary QEMU repository.
Initial base: `aa0b395f56b960fff3011b008333cd3d1fa91c78`.
The primary chat owns main and `docs/BRANCHES.md`; this lane owns this plan,
its implementation, tests and documentation. Keep focused local commits.
Update the checkboxes and evidence notes after actual completed stages.

Immediate milestone (direct user instruction, 2026-12-30): deliver and validate
the real PCF8574/PCF8575 DLL first, including an implementation-only rebuild with
no EXE linker command and identical EXE bytes. ST7789/ILI9341 and bt-test remain
built in for this milestone; their later conversion is not a PCF acceptance
dependency. Preserve the full staged plan below for the subsequent work.

Direct user follow-up: retain the original built-in PCF source and normal
selection until the external provider is fully functional. Keep the built-in
control available for the matched runtime comparison. The first DLL milestone
does not retire the built-in implementation or change the default selection.

Next device milestone (direct user instruction, 2026-12-30): after PCF, deliver
the existing SSD1306 I2C OLED model as its own DLL, before ST7789/ILI9341 and H4.
This does not widen the current frozen PCF build/control family. Preserve the
original `ssd1306` type, control-byte decoder, 128x64 GDDRAM, addressing modes,
reset/VMState and QEMU display callbacks. Keep the normal built-in selection and
the existing ESP32-C3 72x40 panel at address 0x3c (offset 28, magnify 4) unchanged
when the DLL option is off. The DLL remains resident while its console/callbacks
exist; it adds no new display thread, bus adapter or pin polling.

SSD1306 acceptance must cover ordinary and partial command/data transactions,
page/horizontal/vertical addressing, display power/inversion/remapping, pixel
output, reset and independent instances at 0x3c/0x3d on one I2C bus. Check typed
geometry/unknown-property errors, enabled/disabled startup selection and the
existing C3 panel workflow. Use always-on byte/pixel/closure checks; the current
modular OLED smoke test contains assertions and is not full acceptance by itself.
Collect its actual implementation-only DLL rebuild with zero core compilation
and EXE link commands under the fixed-host import-surface contract.

The user reiterated that device implementation edits must compile independently
of the core. For compatible API/ABI and configured inputs, a module-only rebuild
must compile/link the device DLL with zero core compilation or EXE link commands.
Use the existing host's headers/configuration, import library and bootstrap
binding. A core API/ABI change is a separate paired-build operation; it must not
silently replace an installed or pinned runtime.

Startup loading is the delivery scope. Hot unloading, device removal during a
transaction and live DLL replacement are excluded. Installed and consumer-pinned
runtimes stay unchanged. Neither this plan nor a successful build authorizes
physical hardware actions, automatic publication or replacing installed QEMU.

## Bus topology requirements

Direct user clarification, 2026-12-30: one bus may serve multiple devices.
I2C instances share a controller/bus with independent addresses and state. The
first PCF acceptance sequence includes four instances at 0x20, 0x3f, 0x21 and
0x27 on I2C0; the retained-pair sequence was collected. Acceptance of the
newer address policy on the current source remains pending.

SPI must distinguish ordinary devices selected by separate CS signals from an
ordered serial chain. For a chain such as multiple HC595 registers, serial
output feeds the next register's input and the latch signal publishes shifted
state. A shared-CS fan-out is not that topology. Keep ordinary SSI selection and
existing devices unchanged. Prefer a bounded composite chain model, configured
by normal QOM properties, so its DLL handles the shift/latch state directly and
can retain bulk transfers without a new generic per-byte host adapter.

HC595 is not implemented in the current tree. Its chain belongs to the later
SPI stage, after the PCF milestone, with explicit chip-specific signal/bit-order
semantics and tests for propagation order, latch edges, reset and independent
chains/CS selections. Connection descriptions must state topology and wiring
explicitly; any necessary shared SSI/profile changes need the existing contract
review and affected-model regressions.

Runtime pin modes are part of this topology contract. Physical wiring remains
fixed while SoC IO_MUX/GPIO-matrix registers select the active driver, direction
and input route. A GPIO-to-SPI or SPI-to-GPIO transition must preserve the
external device instance and protocol state. Existing hardware-SPI routing
checks remain authoritative; an event-driven GPIO bit-bang path must feed that
same device state. Preserve the accelerated byte/bulk path and prevent duplicate
clock/data consumption when handing between paths. Do not poll pins or reload a
DLL when firmware changes a mux register. Validate direction/tristate/CS/latch
changes and transitions during partial transfers under the delivered device's
actual clock/bit-order semantics. These are later SPI-stage requirements, not
implemented or accepted by the first PCF packet.

The user's follow-up requires per-chip documented pin capabilities to guide
future external-device wiring. See [the pin reference](../esp-pin-capabilities.md)
for all eleven existing ESP machine models, explicit package/revision scope,
direct/matrix/analog/low-power modes and current QEMU implementation limits.
Resolve its marked H4 documentation gaps before accepting new H4 wiring routes.
This reference adds no runtime dispatch or automatic pin-mode changes.

The selected path must follow the controller's current IO_MUX/GPIO-matrix
configuration, including valid hardware routes on alternate pins. Default pin
numbers alone do not determine whether an exchange is hardware-driven. Refresh
cached routing when the guest changes configuration; deliver hardware traffic
only to the connected endpoint. GPIO edge handling applies when firmware
actually drives those edges, not as an automatic fallback for misrouted hardware
traffic. Keep the same device state across route changes without per-access
route searches or polling.

## I2C address configuration requirements

Direct user clarification, 2026-12-30: each address-configurable model must
validate its documented permitted 7-bit address set and expose its physical
address-selection inputs as startup properties. PCF A0/A1/A2 and SSD1306 SA0
have chip-specific encodings. Resolve the effective address from the model
variant and configured straps, and reject conflicting explicit `address`
settings. Preserve existing valid machine defaults and distinguish PCF8574 and
PCF8574A compatibility rather than assuming every PCF has the same address set.

Reject two endpoints with the same effective address on the same actual I2C bus
using an ordinary QOM realization error. The same address on separate buses is
valid. Audit existing aliases, multi-address/general-call devices and I2C muxes
before selecting a shared collision check. ESP socket proxies and their private
child buses must agree on the effective endpoint address without double-counting
an endpoint on different bus objects. Validate straps/ranges/conflicts,
same-bus rejection, separate-bus acceptance and failed-realization cleanup.
Live readdressing is outside this startup configuration stage.

These requirements postdate the frozen PCF07 source and are not established by
its successful original PCF behavior suites. Define and review the exact shared
I2C/property/wrapper scope before implementation and affected-model execution.
The [concrete startup address contract](I2C_STARTUP_ADDRESS_CONTRACT.md) records
the proposed hook, per-chip defaults/ranges, alias/general-call boundary,
wrapper ownership, exact file scope and required regressions for that review.
That review is complete, and the six-file implementation plus always-on unit
and real-device address oracles are prepared. Derived addresses preserve the
explicit-user distinction; reparent checks preserve realized state. Native
current-source, built-in/DLL, wrapper lifecycle and ESP32/C3/S3 acceptance are
pending. The [remaining policy inventory](../i2c-address-policies.md) explicitly
limits new silicon range policies to the delivered PCF/SSD models.

## Existing constraints

- Both upstream QEMU and the Espressif fork reject native Windows
  `--enable-modules`. TCG instrumentation plugins are a separate facility.
- Our peripheral models already have QOM/qdev or chardev ownership, but current
  Meson rules generally compile them into the executable or static sourcesets.
- GPIO, I2C and SPI controllers belong to the SoC. External devices and their
  connection descriptions can become plugins without moving those controllers.
- Some pin mappings and peripheral creation are currently in the machine code.
  Existing machine options and defaults must retain their behavior.
- Compilation is already incremental. The expected additional benefit is
  avoiding a full executable relink for implementation-only plugin changes.
  Measure this; do not promise a speedup from the architecture alone.

## Architecture baseline and decision gate

The decision gate selects the existing Linux internal QOM module contract for
this delivery. See [the concrete contract](WINDOWS_DEVICE_MODULE_CONTRACT.md).
Models keep TypeInfo, qdev/chardev properties, existing bus callbacks, reset and
VMState. This is a paired-build interface, not a stable external C ABI. An
implementation-only change requires a DLL rebuild and a fresh QEMU process.

First compare this with porting the existing QOM module machinery to MinGW.
Record the actual export/import-library and build-stamp requirements. Reuse
existing loader/build infrastructure where it reduces work. If that route is
demonstrably smaller while meeting the required independent build and supported
bus contracts, amend this design with a focused rationale before implementation.
Do not turn the audit into an open-ended alternative-design phase.

## Ordered implementation plan

### 1. Inventory and freeze the shared contract

- [x] Read applicable AGENTS instructions and relevant C/refactoring guidance.
- [x] Inventory current GPIO/I2C/SPI/chardev adapters, machine wiring, model
  dependencies, reset/IRQ/timer ownership, settings and VMState behavior.
- [x] Select the loader/ABI route using the decision gate above. Document the
  exact public interface, allowed shared files and untouched default paths.
- [x] Define startup lifecycle and error unwinding: discover, load, validate,
  register, instantiate, connect, realize, reset, run and orderly shutdown.
- [x] Obtain the required shared-code contract review through the primary
  owner. The human has already authorized the task; no generic permission loop.

Exit: a concrete reviewed contract, implementation file list and validation map.

### 2. Bind the existing QOM contract and module build targets

- [x] Add versioned bootstrap metadata with structure size, pointer width,
  exact paired executable digest, module identity and declared QOM types.
- [x] Preserve existing QOM/GLib/CRT ownership by using the same headers,
  configuration and MinGW toolchain and shared dependency DLLs as the host.
- [x] Specify multiple instances, unique module/type/instance identities and
  rejection of duplicate or incompatible registrations.
- [x] Retain existing typed QOM settings, bounds and unknown-property rejection.
- [x] Add separate Meson DLL targets and a small independent example module.
  Provide an optional feature selection without changing existing defaults.
- [ ] Keep dependencies and exported symbols explicit. A plugin-only build
  target must not depend unnecessarily on relinking the QEMU executable.

Exit: independently buildable benign test DLL and ABI compatibility tests.

### 3. Implement Windows startup loading and settings

- [x] Load explicitly selected libraries through a constrained absolute-path
  lookup using the existing GLib facilities or the appropriate Windows API.
  Do not depend on the current directory for DLL dependency resolution.
- [ ] Validate bitness, required entry points, ABI version/size and declared
  capabilities with actionable errors and complete partial-failure cleanup.
- [ ] Define and document one canonical configuration grammar using established
  QEMU object/device options where practical. Cover library, instance ID,
  device type, enabled state, bus/address/CS/pins and typed device properties.
- [x] An explicitly disabled entry must not load its DLL or create its device.
  Reject bad settings before realization; never silently ignore a property.
- [ ] Keep libraries loaded for all owned objects/callbacks through shutdown.
  No hot-unload operation is exposed in this stage.

Exit: enabled, disabled, multiple-instance and invalid-configuration cases work
with the real Windows executable, not only mocked loader calls.

### 4. Preserve existing bus, GPIO and lifecycle contracts

- [x] Retain GPIO input/output and IRQ callbacks and the existing I2C adapter
  for address selection, events, byte transfers, partial transactions and reset.
- [ ] Retain the SPI/SSI adapter for CS/DC/reset lines and transfer semantics,
  retaining required bulk-transfer behavior for displays.
- [ ] Verify multiple SPI devices with independent CS selections, and add an
  explicit ordered shift-register-chain path for HC595 without treating MOSI
  fan-out as serial propagation. Preserve the existing SSI/default paths.
- [ ] Validate runtime IO_MUX/GPIO-matrix changes between GPIO and SPI, including
  event-driven bit-bang and accelerated transfers using one persistent device
  state, partial transfers and absence of duplicate clocks or pin polling.
- [ ] Retain the chardev/HCI-H4 adapter for the external Bluetooth fixture.
  Internal ESP32 controller/VHCI implementation remains a separate task.
- [ ] Use QEMU virtual time and the established main-loop ownership for timers.
  Do not add uncontrolled host threads or wall-clock-driven device behavior.
- [ ] Define shutdown and reset ordering and test stale callbacks, failed
  realization and repeated instances. Required checks remain always-on.
- [ ] Implement bounded state save/restore where supported. Otherwise explicitly
  block migration/snapshots for the new opt-in mode; retain built-in behavior.

Exit: actual bus traffic reaches a DLL device and its outputs return through
the normal QEMU GPIO/IRQ/frontend paths, with deterministic lifecycle ownership.

### 5. Deliver real device DLLs in increasing complexity

- [x] Build the original PCF8574/PCF8575 models as DLLs and validate the retained
  Xtensa pair against the existing built-in byte/latch/GPIO/IRQ oracles, including
  partial transfers, multiple addresses/instances and reset. PCF07/08/09 provide
  the collected baseline, startup and changed-DLL traffic evidence.
- [ ] Complete the PCF current-tree delivery with the fixed-host import boundary,
  new address strap/range/collision contract and affected-model regressions.
- [ ] Deliver the existing SSD1306 I2C OLED as the next independent DLL. Preserve
  GDDRAM/command/addressing behavior, panel geometry and QEMU frontend lifetime;
  validate pixels, reset, two addresses/instances, selection/settings and the
  existing C3 72x40 workflow without changing default built-in configurations.
  The guarded provider and shared Pixman dependencies are prepared; the model
  protocol and display bodies are retained, with startup address preparation
  added separately. Actual native/pixel/C3 acceptance remains pending.
- [ ] Deliver the original ST7789/ILI9341 SPI display models as DLLs. Preserve framebuffer,
  command/DC/CS, rotation, pixel/bulk-transfer, reset/backlight and host controls.
  Use the existing paired-build QEMU frontend contract and host ownership.
- [ ] Deliver the existing synthetic Bluetooth protocol/profile cores as a DLL
  behind the H4 adapter. Preserve actual profile wire bytes, queues, flow control,
  event order and security admission. Bind established host entropy callbacks;
  do not replace cryptography, firmware hosts or internal controller behavior.
- [ ] Keep the current built-in selections operational and default. Do not claim
  that every upstream peripheral, SD model or internal controller has migrated.
  Record further device conversions explicitly instead of silently widening scope.

Exit: users can select and configure useful existing devices as separately built
DLLs. A framework with only a dummy module does not complete this task.

### 6. Validate compatibility and failures

- [ ] Run native ABI/loader tests in ordinary and optimized/NDEBUG modes,
  including missing DLL/entry, wrong ABI/size, unsupported settings, duplicate
  IDs/types, initialization failure, multiple instances and disabled loading.
- [ ] Exercise real GPIO/I2C/SPI/H4 paths, reset, partial transactions, teardown,
  failure cleanup and instance isolation. Compare against independent existing
  byte/pixel/state oracles instead of merely mirroring the new implementation.
- [ ] Run relevant full existing-model regressions, including ESP32, ESP32-C3
  and ESP32-S3 for shared infrastructure changes; include ESP8266 when touched.
- [ ] Verify default-off runs use the existing paths and retain observable
  behavior. Test actual startup and natural process/output/reader closure.
- [x] Freeze source/tool/runtime/configuration inputs and finite workload bounds
  before substantial compiler/native/guest families. Coordinate actual resource
  reservations with the primary owner; honor announced physical paced windows.
  Preserve first negatives and use corrected fresh cases without hidden retries.
  Collected families include probe02, the retained PCF pair and the failed
  current-tree configure/unit-build checkpoint; this grants no following run.

Exit: collected functional evidence for the actual Windows DLL path and existing
workflows. Compilation alone is not runtime acceptance.

### 7. Measure the build benefit

- [ ] Use matched compiler flags, target selection and source changes to measure
  initial build and implementation-only incremental rebuilds for built-in and
  DLL variants. Separate hashing/construction, compile, link and test time.
- [x] Demonstrate on the retained Xtensa pair that a same-import-set plugin
  implementation edit rebuilds that DLL
  with zero core compilation/EXE link commands, while the main EXE content
  remains unchanged and the new DLL is actually used
  after process restart. Record cases that legitimately rebuild shared code.
- [ ] Extend this proof to a new already-exported host import and a normal
  tracked checkout edit, with a stable configured core version label and no
  implementation archive dependency on the host symbol/EXE target.
- [ ] Report observed build timings and any runtime dispatch/bulk-transfer cost
  with their workload and limits. Do not infer a performance win from file count.
- [ ] Compare built-in and DLL PCF runtime cost under the direct user request.
  Match unchanged model bodies, core configuration, dependency linkage,
  toolchain and optimization. Reuse qualified build objects where the exact
  registration/link projection permits it; an older installed EXE is not a
  matched baseline. Measure startup separately from fixed-count input/output
  batches, recording QEMU user/kernel CPU time, wall throughput and paired
  variation after fixed warmup with alternating arm order. Keep transport,
  controller, checks and trace costs explicit. Do not infer isolated callback
  cost or results for other providers from PCF QTest timing. See the
  [runtime comparison procedure](../validation/windows-pcf-runtime-comparison.md).

Exit: reproducible evidence of independent module builds and an honest comparison
of development turnaround, including any setup or ABI-maintenance cost.

### 8. Documentation and handoff

- [ ] Document building a single DLL, startup selection, disabling a module,
  configuring multiple instances and diagnosing compatibility errors.
- [ ] Include working examples for the delivered I2C, SPI and H4 devices and
  clear compatibility/version rules. Describe trusted native-code loading.
- [ ] Update this plan with actual source commits, completed checks, failures,
  unresolved limits and measured build results; preserve the original scope.
- [ ] Inspect staged content for personal data/secrets before every focused
  commit. Inspect exact outgoing content/history before any separately
  authorized publication. Keep raw runs, binaries and private metadata local.
- [ ] Hand the clean tested branch and sanitized report to the primary owner
  for final integration review. Do not edit the primary checkout/index or
  update installed runtimes. Main catalog changes remain with its owner.

## Completion criteria

The task completes when the actual Windows executable can load useful external
device DLLs at startup, select/disable them and apply independent instance
settings; those DLLs build independently; delivered device behavior and affected
existing models pass collected tests; and the build-time comparison and usage
documentation are available. Hot unloading and physical hardware acceptance
are not required for this stage.

Current checkpoint: phase 1 reviewed; PCF build/loader source prepared. The PE
reader's eight file tests passed. The actual probe02 feasibility family passed
24 commands and 12 native controls in ordinary and O2/NDEBUG modes, including
function and DATA/static-pointer imports, rejected constructor cleanup and
disabled loading. Full source/tool/runtime checks passed before and after;
all children, descendants, output EOF and readers closed naturally. Its total
54.97 seconds includes input/collection work and is not a device/build benefit
measurement. See the [sanitized receipt](../validation/windows-device-dll-probe.md).
The retained Xtensa PCF baseline and same-import-set no-core/no-EXE-relink proof
now pass through PCF07, read-only PCF08 ledger recovery and fresh PCF09 traffic.
The original PCF08 collector verdict remains failed. See the
[collected PCF evidence](../validation/windows-device-dll-pcf.md) for exact scope.
Current merged-tree compatibility and the broader import-set/address contracts
remain pending. SSD1306 DLL source is prepared; default builds retain the built-in
display and H4 models. No installed runtime replacement is authorized.

The current-tree family at source `6e01c915cc` configured successfully and passed
the selected dependency and fixed-host graph inspections. It then stopped at
the new I2C address unit's link because that standalone target omitted the
existing `hw/core/gpio.c` implementation. Commit `e9bdc8251e` corrects only that
test dependency; no native retry was run. Full input and source-restoration
checks, stream/reader closure and final Job zero were independently collected.
No unit execution, main EXE/DLL build, traffic or controlled rebuild occurred.
The original family verdict remains failed. See the
[current-tree checkpoint](../validation/windows-device-dll-current-tree.md).
The lane is paused after this finite stage; all uncompleted acceptance gates
above remain open.

The first real-host family, PCF04, configured successfully and stopped at its
initial EXE link: the existing forced-static Slirp dependency pulled static
GLib alongside the shared import library and left Slirp DLL imports unresolved.
Full input checks and natural process/output closure passed; no PCF controls or
implementation edit ran. Preserve this negative. The focused correction chooses
shared Slirp only for the opt-in mode; a fresh bounded successor must collect
the real milestone. See the [PCF validation record](../validation/windows-device-dll-pcf.md).
