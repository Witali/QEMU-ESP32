# Wi-Fi HLE for unchanged firmware

Updated 1 January 2027. Status: separate experimental preparation. The primary
development path is the hardware/register model. Profile inspection and a
synthetic fixture constructor are implemented; runtime hooks, driver emulation
and network traffic are not implemented or qualified.

The human-selected requirement is to run the same original firmware image on
the board and in QEMU. Do not patch its instructions, rebuild it for an emulator,
replace its SDK libraries, or add an OpenETH guest driver. The model and any
optional experimental emulation profile must supply behavior inside QEMU.
The [application roadmap](ESP8266_APPLICATION_ROADMAP.md) retains the complete
Hello World and actual yoRadio goals.

## Experimental boundary

Use an explicit, default-off high-level emulation (HLE) profile to replace the
selected low-level Wi-Fi driver behavior. Preserve the actual guest application,
FreeRTOS, event loops, adapter glue and lwIP where the qualified boundary permits.
Keep the existing hardware-model path available with its original defaults and
unsupported-access diagnostics. Earlier register-model results retain their
original source, products and limitations.

The human subsequently chose continued complete hardware/port emulation as
the primary path. Keep this design as a separate experiment; do not replace
the default hardware model, its unsupported-access results, or the physical
comparison work with a successful API interception log.

Uniformity across ESP models means one packet/backend service, lifecycle
conventions and test criteria, with separate verified chip/SDK/ISA adapters.
It does not mean identical addresses, layouts, calling conventions, ROM tables,
interrupt routing or defaults. ESP32, ESP32-C3 and ESP32-S3 receive no implicit
HLE support from an ESP8266 profile.

OpenETH is an emulated Ethernet MAC with registers, descriptors, DMA and IRQs.
Its existing guest-driver workflow remains useful and unchanged. Providing that
MAC alone does not make an original Wi-Fi-only binary use Ethernet. This HLE
path therefore uses QEMU's packet/backend infrastructure below an emulated
Wi-Fi driver API, without requiring guest firmware changes.

## Source findings and implemented inspection

The local retained ESP8266 RTOS SDK source and ordinary station ELF establish:

- `esp_wifi_init` calls `mac_init` before `esp_wifi_init_internal`, then runs
  additional SDK initialization and installs default Wi-Fi event handlers.
  Replacing only the internal initializer does not avoid the earlier PHY path;
  returning success from the public wrapper would omit required guest work.
- The selected functions include SDK Flash/IRAM code, not only mask-ROM code.
  A name containing `rom_` does not establish a mask-ROM entry or its ABI.
- The linked `ethernetif_init` uses `lwip/port/esp8266/netif/wlanif.c`.
  `low_level_output` passes an `esp_aio_t` to `ieee80211_output_pbuf`.
  The completion callback releases a guest pbuf. The AIO descriptor is a local
  stack object, so retaining its pointer after return without proving lifetime
  and copying rules is unsound. `esp_wifi_internal_tx` is not a sufficient
  substitute for this actual transmit path.
- RX registration, guest allocation, custom pbuf disposal and
  `esp_wifi_internal_free_rx_buffer` form a separate ownership contract.
- `esp_event_send` forwards to the new and legacy guest event loops. Their
  dispatch and the adapter's actual DHCP path must continue to execute.
- The retained QEMU plugin header states that the write-register callback mode
  is unused and plugins cannot change system register state. It does not supply
  the proposed PC/register redirection mechanism.

These are code-path findings, not a complete runtime ABI or driver contract.

[The bounded inspector](../tools/esp8266_wifi_hle_profile.py) reads an ELF32
little-endian Xtensa executable and inventories selected executable function
bodies using address, size and code hash. It exports selected data-symbol
layout only, without data contents, credentials or a full firmware fingerprint.
It refuses malformed/ambiguous authorities, wrong target/ranges and unsupported
qualification claims. A pure current-code guard rejects mismatched or incomplete
function reads. Neither an inventory entry nor a matching hash authorizes a
runtime hook or proves a calling convention.

The ordinary station ELF yielded 26 selected functions; `esp_wifi_stop` and
`esp_wifi_set_storage` were absent in that link. Eight synthetic controls pass
in ordinary and optimized Python, covering malformed inputs, exact code guards,
optional symbols, configuration-data exclusion and read-only CLI behavior.
No guest, device, compiler or network was used by this inspector stage.
Generated profiles remain local build artifacts. The image bytes are unchanged.
The ELF is an external inspection input for preparing a matching profile; it
does not replace or rewrite the original Flash image used by the guest.

[The separate vendor-free call0 fixture](../tools/xtensa_sync_entry_fixture.py)
constructs an original synthetic test ELF for LX106, LX6 and LX7. Its ordinary
callee records A0/A1/A2..A7, returns a distinct fallback result, and leaves a
stack canary and callee-saved marker for assessment. Six pure controls pass
in ordinary and optimized Python. Neither the guest nor an interception was
executed by that preparation; this is not firmware adaptation or ABI acceptance.

Two local shared-CPU patch candidates remain unapplied, uncompiled and unrun.
They are excluded from the active hardware source. The first candidate's
translation-time postprocessing defect is preserved; its successor fixes only
that issue. Independent source review also found these unresolved gates:

- CPU identity is unassigned during ordinary pre-realize installation and is
  assigned by `cpu_list_add` during realization. Requiring both an unrealized
  device and an already assigned CPU index rejects normal installation.
- Architectural break registers and stepping are insufficient to qualify the
  generic CPU breakpoint/watchpoint lists, especially a breakpoint in a skipped
  function body.
- Flushing TBs before freeing a callback does not establish vCPU quiescence or
  safe teardown by itself. Realization failure and cleanup need the same review.

These are source defects in experimental candidates, not runtime failures or
changes to the qualified hardware model. Resolve them before any future shared
CPU application/build or experimental guest. No HLE baseline was launched.

## Implementation sequence and exit gates

1. Freeze a chip/SDK profile against the actual original image. Join function
   bodies and consumed literals, call sites, `call0` register/stack conventions,
   argument sizes, return values, error cases and all guest structure offsets.
   The current inspector supplies only a candidate code/layout inventory.
   Reject a mismatching profile before any emulated driver state or network
   mutation. Do not guess addresses for another SDK link or chip.
2. Review the narrow system-emulation Xtensa entry mechanism before editing
   shared CPU code. A candidate hook at the existing translation boundary must
   preserve instruction/debug/icount ordering, IRQ delivery and EXCM behavior.
   It must be absent from user emulation and inactive for every other CPU/model
   by default. Specify TB invalidation, reset and migration behavior explicitly.
   Do not modify ROM, Flash or RAM instruction bytes to install an interceptor.
3. Qualify a minimal entry/return fixture before driver behavior. Prove exact
   entry matching, unchanged ordinary execution when disabled, argument/return
   register behavior, errors and reset. Test breakpoints, watchpoints, stepping,
   interrupts and task switches; include LX106, LX6/LX7 and existing ESP32/C3/S3
   compatibility as affected. An address list is insufficient evidence.
4. Define the guest-call mechanism and ownership before asynchronous work.
   Guest callbacks must execute as guest code with valid guest stacks and task
   context. A host callback must never call a guest pointer as a native function.
   Calls may block or yield, so one CPU-global pending-return slot is not a
   sufficient task/continuation model. Specify bounded queues, copied descriptors,
   allocation failures, cancellation, disconnect and reset cleanup. Keep required
   operations and all gates in always-on code.
5. Implement one explicit virtual station backend. Model init/config/start,
   connection/disconnection and registration at the qualified boundary while
   retaining the required real guest wrapper/event/adapter work. Do not announce
   a link or address merely because initialization was intercepted. Keep any
   virtual AP/security abstraction explicit; do not claim physical RF, calibration
   or real protected-network authentication from a virtual link.
6. Connect actual TX/RX through QEMU network infrastructure. Bind the AIO/pbuf
   lifetime, completion and receive-release contracts to the selected build.
   Preserve guest lwIP DHCP, addressing, DNS and transport behavior. Test ARP,
   DHCP, DNS, UDP/TCP and bidirectional payload bytes against a controlled local
   endpoint, including drops, backpressure, failure and disconnect/reconnect.
   Success return values without packet delivery are not acceptance.
7. Run the unchanged official station image. Retain complete diagnostics and
   separate driver initialization, link events, actual DHCP address and packet
   tests. Recheck the complete original Hello World cycle with eleven +/-2%
   virtual delays and normal guest-requested restart. Qualify only fresh products
   and preserve existing models and installed consumer pins.
8. Freeze our actual yoRadio image and its selected network/audio/control
   dependencies, then exercise its genuine data path. Use a controlled
   non-musical test stream or authorized user-provided audio. Network, buffering,
   decoding, audio/DMA continuity and repeated stop/start remain required.

Every executable family needs exact source/product/tool bindings, finite owner
bounds, current resources/shared guest capacity and any actual cross-chat hold.
This plan does not authorize a physical transaction, installed-runtime change,
external connection, main integration or publication by itself.

## Current remaining blocker

The runtime entry/return and asynchronous guest-callback ownership contracts
are not yet qualified. There is no HLE station initialization, association,
DHCP, packet or yoRadio acceptance. The preceding hardware-model diagnostic
still stops at host0/block `0x63`/register 1 in the real SDK RF initialization.
That negative is preserved; it does not justify a fabricated driver success.
