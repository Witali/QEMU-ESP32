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

Startup loading is the delivery scope. Hot unloading, device removal during a
transaction and live DLL replacement are excluded. Installed and consumer-pinned
runtimes stay unchanged. Neither this plan nor a successful build authorizes
physical hardware actions, automatic publication or replacing installed QEMU.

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

Use a thin in-process host adapter plus an explicitly versioned C ABI for
external device libraries as the starting design. Keep QOM, QEMU bus objects,
main-loop integration and frontend ownership on the host side. Pass opaque
handles and bounded function tables rather than private QEMU structure layouts
across the DLL boundary. An ABI-compatible implementation change should require
only a DLL rebuild and a fresh QEMU process.

First compare this with porting the existing QOM module machinery to MinGW.
Record the actual export/import-library and build-stamp requirements. Reuse
existing loader/build infrastructure where it reduces work. If that route is
demonstrably smaller while meeting the required independent build and supported
bus contracts, amend this design with a focused rationale before implementation.
Do not turn the audit into an open-ended alternative-design phase.

## Ordered implementation plan

### 1. Inventory and freeze the shared contract

- [ ] Read applicable AGENTS instructions and relevant C/refactoring guidance.
- [ ] Inventory current GPIO/I2C/SPI/chardev adapters, machine wiring, model
  dependencies, reset/IRQ/timer ownership, settings and VMState behavior.
- [ ] Select the loader/ABI route using the decision gate above. Document the
  exact public interface, allowed shared files and untouched default paths.
- [ ] Define startup lifecycle and error unwinding: discover, load, validate,
  register, instantiate, connect, realize, reset, run and orderly shutdown.
- [ ] Obtain the required shared-code contract review through the primary
  owner. The human has already authorized the task; no generic permission loop.

Exit: a concrete reviewed contract, implementation file list and validation map.

### 2. Define the plugin ABI and module build targets

- [ ] Add the public C header with version, structure sizes, fixed-width fields,
  calling convention, exported query/initialization entry and capability flags.
- [ ] Specify who owns every allocation, buffer, callback and error string.
  Avoid cross-CRT allocation/free pairs and C++/GLib/QEMU types in a narrow ABI.
- [ ] Specify multiple instances, unique module/type/instance identities and
  rejection of duplicate or incompatible registrations.
- [ ] Specify configuration types, bounds and unknown-property handling.
- [ ] Add separate Meson DLL targets and a small independent example module.
  Provide an optional feature selection without changing existing defaults.
- [ ] Keep dependencies and exported symbols explicit. A plugin-only build
  target must not depend unnecessarily on relinking the QEMU executable.

Exit: independently buildable benign test DLL and ABI compatibility tests.

### 3. Implement Windows startup loading and settings

- [ ] Load explicitly selected libraries through a constrained absolute-path
  lookup using the existing GLib facilities or the appropriate Windows API.
  Do not depend on the current directory for DLL dependency resolution.
- [ ] Validate bitness, required entry points, ABI version/size and declared
  capabilities with actionable errors and complete partial-failure cleanup.
- [ ] Define and document one canonical configuration grammar using established
  QEMU object/device options where practical. Cover library, instance ID,
  device type, enabled state, bus/address/CS/pins and typed device properties.
- [ ] An explicitly disabled entry must not load its DLL or create its device.
  Reject bad settings before realization; never silently ignore a property.
- [ ] Keep libraries loaded for all owned objects/callbacks through shutdown.
  No hot-unload operation is exposed in this stage.

Exit: enabled, disabled, multiple-instance and invalid-configuration cases work
with the real Windows executable, not only mocked loader calls.

### 4. Add bus, GPIO and lifecycle host adapters

- [ ] Implement bounded GPIO input/output and IRQ callbacks and an I2C adapter
  for address selection, events, byte transfers, partial transactions and reset.
- [ ] Implement an SPI/SSI adapter for CS/DC/reset lines and transfer semantics,
  retaining required bulk-transfer behavior for displays.
- [ ] Add a chardev/HCI-H4 adapter for the existing external Bluetooth fixture.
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

- [ ] Move or share the protocol cores for PCF8574/PCF8575 and deliver real I2C
  DLL devices. Compare full byte, latch, GPIO, IRQ and reset behavior against
  the existing built-in models, including partial reads/writes and addresses.
- [ ] Deliver the ST7789/ILI9341 SPI display plugin path. Preserve framebuffer,
  command/DC/CS, rotation, pixel/bulk-transfer, reset/backlight and host controls.
  Keep presentation/UI integration behind host adapters rather than exporting
  private frontend structures to the DLL.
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
- [ ] Freeze source/tool/runtime/configuration inputs and finite workload bounds
  before substantial compiler/native/guest families. Coordinate actual resource
  reservations with the primary owner; honor announced physical paced windows.
  Preserve first negatives and use corrected fresh cases without hidden retries.

Exit: collected functional evidence for the actual Windows DLL path and existing
workflows. Compilation alone is not runtime acceptance.

### 7. Measure the build benefit

- [ ] Use matched compiler flags, target selection and source changes to measure
  initial build and implementation-only incremental rebuilds for built-in and
  DLL variants. Separate hashing/construction, compile, link and test time.
- [ ] Demonstrate that changing one plugin implementation rebuilds that DLL
  while the main EXE content remains unchanged and the new DLL is actually used
  after process restart. Record cases that legitimately rebuild shared code.
- [ ] Report observed build timings and any runtime dispatch/bulk-transfer cost
  with their workload and limits. Do not infer a performance win from file count.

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

Current checkpoint: plan prepared; implementation and all new workloads pending.
