# Palette-trial SPI assertion review, 2026-12-10

Scope: source, ELF and saved-result review only. No compiler, emulator, debugger,
board, SDK/model mutation or RAW workload was launched. The current assertion
remains separate from the prior volatile-pointer null faults described in
[the earlier diagnosis](ESP32_SPI_LCD_HANDOFF_DIAGNOSIS.md).

## Frozen evidence

Baseline is PowerManga `ca46250f550dc95651997ebe8bbeb6b17a43d4bd`.
Palette candidate is `06201a2dbabce90b4d88503af18c995b401f9195`, branch
`codex/flash-palette-ram`. Its SDK receipt binds ELF
`a824bdfcc7a93af668ecd56008f1d7cc039fb53eaf2dce76dbb1503ebbd939f7`
and Flash `99800af978bd91bce6099f783f8ac461176899d5d2248d18667ae69b30ee6e43`.
Baseline ELF is
`e36061ef3571bd276d627c7f5acb63a2bbc314f67a7d68436c3823754cca3a9b`.
The application owner retains the failed `candidate-functional` UART/screenshots
under `palette-qemu-01`; raw/private artifacts are not copied into this report.

The candidate's first original fixed3/compat/nativeSD40/audio-none functional
run exits 1 with `spi_intr`, local `spi_master.c:1023`,
`host->cur_cs == DEV_NUM_MAX`. Earlier interleaved no-icount B/A observations
exit zero, but are different clock/workload controls. They do not replace the
failed original functional gate. The owner's baseline 40/40 control is historical
positive evidence, not a contemporaneous paired non-reproduction.

The manifest and compile database confirm one generated SPI source with
SHA `f440987daedea86d0bd59fc5faa0ab6a056fddec13f5f8f9dfc728dabe0c431a`,
derived from upstream `a16c00376b85ffcf48b1ba53e96d83dd47f76fd5`. The old
null-reread remedy is present; this is not evidence that it was omitted.

## Source and instruction comparison

The diff changes RGB palette borrowing/reset barriers and a movie RGB/RGB565
union. No LCD, field-service, SPI or interrupt implementation changes occur in
that diff. Native exhaustive conversion/engine controls establish their own
coverage; they do not establish interrupt/RTOS scheduling correctness.

Independent ELF comparison finds equal addresses, sizes and instruction-body
hashes for `spi_intr`, `spi_bus_lock_bg_exit`, `spi_device_polling_start` and
`spi_device_polling_end`. Both complete IRAM text sections are 55,795 bytes,
but their hashes differ. This must not be reported as whole-IRAM identity:
literal/data relocations and runtime layout change. In particular,
`bus_driver_ctx` and `worker_stack` move by 1,280 bytes, while the field-state
object stays at its prior address. Identical relocatable audio/app objects do
not imply identical final pointers or schedule.

The actual saved stack under the ISR resolves through `pm_deflate_read`,
`pm_storage_decode`, `frame_packet`, `sp63_restore`, `pm_jpf_flash_frame`,
`draw_bitmap_in_options`, `option_execution`, `engine_step` and `app_main`.
It is a main-task graphics-decode context, not a main-task panel API call.
This does not show simultaneous main/worker panel calls. The other CPU's
current call, actual SPI host and foreground/background ownership are unknown.

The earlier ownership analysis still applies: color completion is earlier
than full SPI ISR cleanup, but the panel driver's polling paths also acquire
the bus and collect queued results. Main waits for field phase completion;
field service publishes completion with release/acquire ordering; its source
snapshot is copied before DMA uses a separate persistent stripe. No specific
palette-related buffer overrun or lifetime violation was found by this review.
Those source findings do not rule out a timing-sensitive firmware/SDK handoff,
memory corruption or an emulator issue. No cause is assigned by association.

## Smallest unchanged-image discrimination

1. In an exclusive host window, repeat the candidate's original functional
   control once, with the exact frozen image, media, b9 executable and all
   fixed3/compat/nativeSD40/audio-none settings. Then run the baseline's same
   functional control contemporaneously. Preserve both results and the original
   failure; do not substitute the successful no-icount observations.
2. Add only an on-fatal host observation before rethrowing the existing fatal
   predicate. Its same QMP connection stops the VM and captures both CPU PCs,
   SPI2/SPI3 host and lock state, field phase/transfer and current task identities.
   The existing controller owns QMP's single client; do not introduce a second
   competing monitor connection. Original pass predicates remain unchanged.
3. If symbolic decoding is helpful, expose a localhost debugger server without
   startup `-S` and attach only after that fatal QMP stop. Disable register/memory
   writes, inferior calls and breakpoint insertion. Read declared structures
   and static symbols only. No breakpoint or instruction patch is needed.

Minimum fields: host id, `cur_cs`, `polling`, `device_acquiring_lock`,
bus-lock `status`, `acquiring_dev`, `in_isr`, acquiring-device BG state,
both current-task names/PCs, LCD active-transfer identity, and field
phase/pending/next-row counters. Keep raw dumps local; publish only sanitized
numeric/context findings. A post-fatal snapshot can identify ownership context
but is not an exact witness of the preceding two-core interleaving.

If baseline also fails, the failure class does not require the palette change.
If neither reproduces, report bounded non-reproduction. If only the candidate
fails, palette causation still requires narrowing layout/timing versus ownership;
it does not justify changing the emulator. Bound diagnostic host time and stop
owned processes at terminal. An intentional fatal-stop capture is not a full
functional pass, and no newly executed control is claimed here.

The original generic debugger scaffold in this branch targets an older frozen
image and uses fatal-entry hardware breakpoints. It is **not** this proposed
read-only post-fatal method and must not be launched unchanged for this task.

## Verification limits

ELF symbols and byte hashes were read with Python ELF tooling. Native
`addr2line` could not start because of a Windows DLL-relocation error; that is a
host-tool startup failure, not a new guest failure. No replacement SDK/tool was
installed. The application development owner coordinates any future target
window and canonical journal update. All prior failed gates remain retained.

## Executed comparison, 10 December 2026

The human requested the candidate/baseline comparison and QMP state capture on
failure without changing the emulator. The visible preview owner verified its
processes had exited, and the human separately confirmed the window was closed.
Development released its bounded native window before this pair started.

The host controllers are saved at `fa1394f29f41edc06d68f4589f48503b5060bc64`:
`tools/observe_spi_curcs.py` wraps the original runner and its existing UART
fatal predicate; `tools/run_spi_curcs_pair.py` supervises candidate then baseline.
The frozen original functional invocation is taken from the retained queue,
changing only the case Flash and fresh output directory. Both cases use the
same original runner/predicates, shared SD, pinned b9 executable, fixed icount
shift 3, compatibility SD timing, native SD40 and audio/display none. The
original 1,400-second per-case outer ceiling is preserved. There is no debugger,
breakpoint, instruction patch or model/SDK/installed binary change.

The observer obtains layout from each exact ELF. Only after the original fatal
predicate throws does its existing QMP connection stop the VM, verify stopped
status and read both CPU registers, declared SPI host/lock state, field/LCD
transfer state and current task identities. Reads are bounded to internal DRAM.
It saves partial state on capture errors and always rethrows the original fatal
failure. A capture never turns failure into a pass. A stopped post-fatal state
would describe ownership context, not the precise preceding interleaving.

Before target execution, both controller sources parsed; the observer had passed
exact-ELF layout checks, guarded/unaligned memory-parser controls and a complete
fake-QMP capture. An initial supervisor preflight caught an incorrect local
`sd_image.py` dependency path before any target launched. Only that host path
was corrected; no failed guest control is hidden by this preflight correction.

Raw controller output, UART, screenshots and potential state dumps remain local
and ignored under `.build/fatal-pair-20261210-01` in this task worktree.
Eighteen source/image/controller inputs are hashed before, between and after
the cases. The normalized generated launch descriptions must match after
excluding only the case Flash, output paths and QMP port. No old failure,
candidate repeat or human-interrupted baseline artifact is overwritten.

Both cases completed with their original 40/40 predicates true and normal QMP
shutdown, exit 0. Candidate host duration was 604.359 seconds; baseline was
593.406 seconds. Both finished the 17,152-update progression. All eighteen
hashed inputs remained unchanged, and normalized generated launch settings
matched. The original controller flags, guest predicates and deadlines were
not changed. An explicit process check found no owned QEMU processes remaining.

Neither case triggered the fatal UART predicate. Therefore no post-fatal QMP
snapshot was taken and no new SPI ownership context is claimed. This is bounded
non-reproduction on both frozen images; it does not close the first `cur_cs`
failure or establish palette causation, firmware safety, or an emulator defect.

Near baseline terminal, development reported a new direct human instruction to
start a Windows x64 compile/headless smoke without waiting for this pair. The
last observed baseline progress was 16,640 updates at 570.2 host seconds. The
notice is retained with UTC metadata; the actual compiler interval was not
independently measured here. The target and its deadlines were preserved.
Durations above are descriptive and are not performance comparison evidence.

The sanitized source/input/report hashes and all original predicates are in
[`validation/esp32-spi-curcs-functional-pair-20261210.json`](validation/esp32-spi-curcs-functional-pair-20261210.json).
Raw UART, controller output, screenshots and addresses remain ignored/local.
No additional target test, model change, SDK patch, board action, installed
replacement, merge or publication was performed for this comparison.
