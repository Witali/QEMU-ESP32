# Finite public LCD handoff fixture

Status, 12 December 2026: source implemented, 25 pure host contracts verified,
and one explicitly handed-off SDK build passed 546/546 steps, exit 0. The single
A/B/C app image is 194,400 B. The later separately admitted finite A/B/C comparison
passes all three cases; [TARGET.json](TARGET.json) records its exact limits.
There has been no physical run, model change or game admission.
The source-only snapshot in `SOURCE.json` remains the pre-build record at
`65c54b963a156c4125e06d1b4533085abd68af86`;
[`SDK.json`](SDK.json) records the later SDK/config/ELF/package identities.
The original 427b failure and later 40/40 non-reproduction remain unchanged at
`23ded9c3cc724912834ac7efb34ea2c754f98918`. This fixture neither fixes nor
exonerates the SDK, application or emulator. It is outside normal playback and
the 28-ms goal. No production/default/installed-file changes are made.

## Declared experiment

One firmware image selects A/B/C from UART0 before SPI bus initialization.
Each case requires a fresh QEMU process and explicit host admission. One pinned
task owns **all** SPI/panel operations, including setup and teardown:

| Case | API owner CPU | SPI ISR CPU |
| --- | --- | --- |
| A | 0 | 0 |
| B | 1 | 0 |
| C | 1 | 1 |

ISR placement uses the stock `spi_bus_config_t.isr_cpu_id` API. No simultaneous
task API calls are intentionally created. D, SD, audio, game/resources/cache,
hardware tests and automatic repetitions are excluded. All three cases use the
same binary and the same input size; no per-case relink changes layout.

The transport reproduces frozen 650/427: SPI2, SCK14/MOSI13/CS15/DC2/BL21,
no MISO/reset pin, 80 MHz, RGB565, swapXY/mirrorX, no inversion, queue depth 3,
two static DMA stripes of 320x8 pixels. Exactly **4,000 stripe draws per case**
alternate field 256x8 and HUD 320x8 regions. Nonperiodic generated pixel values
are fixture data, not game assets. Canaries surround each static DMA payload.

The owner reuses the two buffers with the same two-pending callback pattern.
It adds no delay/interrupt ACK to the polling/queued seam. Public stock
`esp_lcd_panel_draw_bitmap` supplies polling address/command and queued colors;
public IO deletion reaps real returned transactions. Callbacks only update
owned counters/ring and give the completion semaphore; no printf or private
driver reads occur there. The callback is not declared a driver-idle fence.

Two single-writer 64-entry rings record task and ISR events separately. Entry
serial is published last. They are bounded diagnostic context, not a complete
preceding interleaving. Counter `inflight_peak` is submitted-minus-callbacks
immediately before the public draw call, not an independent hardware DMA count.
The fixture keeps its DMA buffers and callback semaphore alive throughout.
Its 6-KiB owner stack, buffers and rings are standalone fixture memory, not game
RAM/performance admission. Existing watchdogs/assertions remain enabled.

Each host case has a **120-second total ceiling**, reserving the final five
seconds for owned-process cleanup (115 seconds of active control). There is no
CLI override or adaptive retry. The host verifies exact counts, zero task API
overlap/canary/core errors, expected owner/ISR masks, 8,004 task events and 4,000
ISR events, completed public cleanup, matching UART/QMP state and QEMU exit 0.
A fatal UART record is never accepted as success after a later reboot/DONE.

## Executed finite comparison

The separately authorized A/B/C window used the same frozen source 65c54b image
and unchanged b9, fresh processes and one UART selection per case. All three
pass exactly 4,000 submitted/4,000 callbacks, 8,004 task events/4,000 ISR events,
zero API overlap/canary/owner/ISR-core errors, public cleanup and matching final
UART/QMP counters. Actual owner masks are A=1/B=2/C=2; callback masks A=1/B=1/C=2.
Each QEMU and host controller exits 0, and all 9 common input hashes remain
unchanged. Normalized QEMU commands differ only by local output/QMP endpoint.
No adaptive repeat or D/contention case was run. All owned processes stopped
and the exclusive host window was explicitly released.

Outer host durations are A=6.922/B=6.921/C=7.032 seconds, descriptive only. Logical
submitted-minus-callback peaks are A=1/B=2/C=1; they do not measure hardware DMA
concurrency. No fatal occurred, so no live post-fatal or reset-phase witness
was obtained. Normal final counter reads are not fault snapshots. A/B/C all
passing does not prove that affinity fixes the original game failure: that
game changes serialized owners across main/movie/worker and has other load.
Its first 427 assertion remains open, as do physical and 28-ms playback goals.

## Source/observer contract

`transport.json` is strict: only the declared A/B/C/count/clock/geometry passes.
`prepare.py` accepts the three pinned IDF6.1.1 driver files and reproduces the
already qualified upstream overlay SHA256
`f440987daedea86d0bd59fc5faa0ab6a056fddec13f5f8f9dfc728dabe0c431a`.
It writes into the isolated build only. The original `esp_hw_support` target
has exactly one SPI source replacement; shared SDK files are never written.
Package creation rejects source changes since configure, missing build
assertions/watchdogs, wrong overlay or duplicate SPI sources.

`tools/observe_spi_curcs.py` has an explicit `lcd-fixture` layout profile. It
requires actual SDK SPI/lock/TCB symbols and this probe's state/rings. There are
no fake `field`/`active_transfer` game symbols. The default **game** profile still
requires every original game field/type. Its exact 427 ELF layout was compared
with the saved pre-fixture layout and matched. All reads remain bounded to
declared internal DRAM; no GDB, breakpoint, instruction patch or model edit.

On fatal, the same QMP connection stops the guest and captures both CPU
registers, SPI2/SPI3 lock/task context and fixture counters/rings, retaining the
failure. Reset/new-boot after the first fatal makes ownership **invalid**;
absence of a reset marker is **unproven**, not pre-fatal history. A normal final
counter read is labelled finite completion, never a fault snapshot.

## Pure host verification performed

`test_contract.py` passes 25 tests without a compiler or live target. They cover
missing/wrong counters and cores, duplicate/stale/post-fatal DONE, bounded
commands, strict profiles/rings/scalars, a complete fake-QMP fixture capture,
reset semantics and the exact generated f440 overlay/header from unchanged
local SDK input. No future compiled fixture ABI/runtime is thereby qualified.

```powershell
$env:SPI_FIXTURE_IDF_ROOT='<pinned IDF6.1.1>'
& '<IDF Python>' -B research/spi-lcd-handoff/test_contract.py -v
```

The actual built ELF admits the strict fixture layout and no-execute host
preflight. Its state is 72 B, rings 1,024 B each, SPI host/attr/lock 136/96/64 B,
and TCB 100 B. The game's TCB is 112 B; offsets are resolved from this fixture's
own ELF. Package creation verified one generated f440 source and the required
assertion/watchdog settings. This is build/read-layout evidence, not execution
or a game fix. Flash SHA256 is
`a131abb5d77cc8de31b3d912af07003cc522b397baee8e505d98f4e67b3d7ea0`;
ELF SHA256 is `184cf987e1147f640de1b3d9dc2470cadd46ba25ce5a3355b995f3bd0db3e74c`.

## Deferred build and target commands

Run only after the explicit SDK/target host handoff, using the existing pinned
IDF environment. Keep every generated output under this task `.build`:

```powershell
& '<IDF Python>' '<IDF_PATH>/tools/idf.py' -C research/spi-lcd-handoff/firmware -B .build/spi-lcd-fixture-sdk -D SDKCONFIG='<absolute task>/.build/spi-lcd-fixture-sdk/sdkconfig' build
& '<IDF Python>' -B research/spi-lcd-handoff/package.py --build .build/spi-lcd-fixture-sdk --output .build/spi-lcd-fixture-package
& '<IDF Python>' -B research/spi-lcd-handoff/run.py --case A --package .build/spi-lcd-fixture-package --qemu '<pinned b9 exe>' --output .build/spi-lcd-fixture-A --execute
```

Source preflight without `--execute` opens no process/socket. B and C need their
own explicit selection and fresh output. No host script calls a programmer or
COM port, starts a visible window, records audio, or changes system settings.
Raw UART, screenshots/state, binary packages and generated SDK inputs stay
ignored/local. A B-only failure would narrow a cross-core seam; A/C passes do
not prove its hardware cause. Finite non-reproduction leaves the original
application issue open. Any added contention or mitigation needs a new scope.
