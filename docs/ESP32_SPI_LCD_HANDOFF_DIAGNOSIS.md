# Frozen SPI/LCD ownership diagnosis, 2026-12-09

Status: source/ELF diagnosis only. The supplied SDK contains the volatile-pointer
pattern addressed by an upstream SPI bus-lock fix. Both null-fault signatures
match it closely. The separate `cur_cs` assertion remains unexplained. There is
no justified QEMU implementation change, no new debugger observation and no
full-suite acceptance. No SDK, firmware, model, installed executable or board
was changed in this diagnosis.

## Exact inputs and three preserved failures

PowerManga source is `adc979fde34f3f60813860227544d383e416781f`, branch
`codex/audio-board-integration`. Unified placement implementation is `4c6938f`;
the runtime field/cache/audio paths are retained from `b24baa3`. The owner's
sanitized three-control receipt is `99e8117`, journaled at `c8245b543a99305fa4241542315c9fcad5234653`.
Original failed UART logs and images remain in the application's ignored builds.

All controls use pinned b9, SHA-256
`b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf`,
two CPUs, single TCG/fixed shift3/sleep=off, compatibility/native SD40 and audio
backend none. They are diagnostic/functional conditions, not physical timing.

| Control | Frozen application/image | Observed fatal path |
| --- | --- | --- |
| Unified first | App 4,126,448 B, SHA `9521acc4bb415a85bf43f3552d8e00bda6aed41ff7b4a4ba81a86fc50d6d202c`; Flash `5036dffd0f5b28a2423cbfaa49883bd5c3b0d2c8d2fc21964ccd183bf8c874fa` | SPI ISR `cur_cs == DEV_NUM_MAX` assertion, local `spi_master.c:1023`, around guest 78.7 s during paused return/re-admission; 357 preceding fields complete without field errors. |
| Unified repeat | Identical image/ELF/model | Core0 LoadProhibited, PC `0x40082bd9`, EXCVADDR `0x8`, around 53.7 guest s; 77 fields submitted/76 completed, one active. |
| Fresh legacy layout | App 2,029,376 B, SHA `3d2a160253a01ec75742499f81712dd96f4c9525b3bae8c02e8be373987b6713`; Flash `f16d625556b118afb664fce11e3941767ff15a40f5ffc190d7016b6d66784ffe` | Core0 LoadProhibited, PC `0x40082c4c`, EXCVADDR `0x0`, local `spi_bus_lock.c:591`, around 81.856 guest s; 369 submitted/368 completed, one active. |

The legacy failure shows that enlarged factory placement is not required for
this failure class. It does not prove all unified MMU/resource accesses valid,
nor establish that the assertion and both null faults have one cause. None of
these failed controls is a full-game pass.

## SDK provenance and exact ELF result

The SDK directory is ignored local input, not an independent Git checkout.
Running Git there can resolve the parent application repository; its revision
is not SDK identity. The application owner compared these files with members of
the retained `local_tools/downloads/esp-idf-v6.1.1.zip` and found exact equality:

| SDK file | SHA-256 |
| --- | --- |
| `components/esp_hw_support/spi_bus_lock.c` | `fc0d43dc419c3b1e57ddc431569a732d13f0012b4ea4030701b9f13a392d31e8` |
| `components/esp_driver_spi/src/gpspi/spi_master.c` | `a1c65d5f9ac3338a146ff5c3cb191b2eab0986bc885acefe36a29e3dd62f9c59` |
| `components/esp_lcd/spi/esp_lcd_panel_io_spi.c` | `230e05edb44c095fa1a10dbf8fc67444ac390a48ae3c1950efcb40a8438606db` |

This diagnosis independently rehashed those exact local files. A suspicious
scheduling comment is therefore not evidence of a recent local SDK patch.
Different old/fresh debug-object file hashes alone are not executable deltas.

The exact unified ELF resolves `0x40082bd9` to `bg_exit_core` at local line 571,
inlined by `spi_bus_lock_bg_exit:825`. Callers resolve to `spi_intr:1087` and
`_xt_lowint1:1262`. Its emitted instruction sequence is:

```text
0x40082bd0  load acquiring_dev from lock+4
0x40082bd2  branch away if that value is zero
0x40082bd7  reload acquiring_dev from lock+4
0x40082bd9  load mask from the reloaded pointer+8
```

Under ordinary execution, the +8 fault means the second value is null after
the first passed its check. The legacy +0 site is the other repeated pointer
access before the semaphore-resume helper. No task-side writer was observed
by a debugger, so this does not identify which specific release changed it.

An independently reported ESP-IDF race has these same +8/+0 signatures,
including a stock ST7789 panel using mixed polling commands and queued color
transactions. Upstream fixes cache the acquiring pointer and use the scheduler's
selected device instead of rereading the shared pointer in the resume branch.
These are corroborating source references, not new local execution results:
[issue 18527](https://github.com/espressif/esp-idf/issues/18527),
[upstream fix a16c003](https://github.com/espressif/esp-idf/commit/a16c00376b85ffcf48b1ba53e96d83dd47f76fd5),
[related upstream commit a92fed0](https://github.com/espressif/esp-idf/commit/a92fed0).
No released-version inclusion is inferred from a folder/version label.

## Callback lifetime and sequential cross-core ownership

The frozen application initializes LCD once on the CPU0-affine main task.
`pm_lcd.c:26..32` gives a global counting semaphore from the color callback;
there is no borrowed field pointer in callback context. The semaphore and DMA
stripes retain application lifetime. Field rows read the immutable snapshot
before submission into the separate DMA stripe; the SPI ISR does not read
`field.words` directly.

The callback precedes SPI driver's `cur_cs` reset and result-queue publication.
Consequently it is not a complete driver-idle fence. However, the stock panel
driver's parameter/color paths acquire the bus and collect outstanding results
before polling. An early semaphore alone does not establish incorrect API use.

The application intends serialized panel ownership:

- Main waits for field `ACTIVE` to finish before HUD or direct output. HUD
  transfers complete before the next field snapshot is published.
- Core1 service finishes the LCD transfer, clears the active-transfer pointer,
  then publishes `DONE` with release ordering. Main observes phase with acquire
  ordering before freeing/reusing the optional snapshot.
- Core0's service hook only collects/pumps audio. It neither redraws the panel
  nor changes the framebuffer. UI/font pressure calls the field wait/release
  hook before using the shared word-memory budget.

Relevant frozen paths are `pm_field_present.c:30..46,85..135`,
`pm_lcd.c:107..161`, `pm_engine_video_output.c:14..24`, and
`app_main_engine.c:217..222,246,497..502`.

This is source-level ownership evidence, not a measured absence of overlap.
The non-atomic LCD active pointer is not a general cross-task mutex; callers
outside this protocol would need separate analysis. Native FIFO/lifetime stubs
do not exercise the real IDF bus lock.

Even serialized tasks can race an ISR on another core. The panel's short
command transactions poll while color transactions queue; its internal bus
release can run concurrently with completion ISR work. SPI ISR allocation
defaults to the initialization core (CPU0 here); field service is on
`pm_compute`/CPU1. A task-only mutex does not serialize those ISR pointer reads.
Pinning only the ISR to CPU1 would still leave main's HUD/menu calls on CPU0;
it is not an established all-path remedy. Neither callback delay nor an
emulator IRQ change is supported by this evidence.

## Separate assertion and next discriminating validation

At the first assertion, the ISR expects no current device after the
background-entry/completion handling. Possible causes include a foreground/
background handoff inconsistency, concurrent device API use or other state
corruption. The actual host index, polling state and both tasks at that moment
were not captured. The null-reread fix is not claimed to repair that assertion
or all stale-resume semantics.

Development owns the next controlled experiment: a hash-guarded, opt-in copy
of the exact upstream source change compiled through the original IDF target,
without modifying shared SDK files. Rebuild/relink, preserve Flash bounds and
source inputs, and run the unchanged full predicates. Preserve any remaining
assertion or fatal signature separately; a disappearing null fault alone does
not establish full stability. There is no justified QEMU patch at this point.

## Prepared debugger scaffold, not executed

`tools/diagnose_spi_lcd_handoff.py` prepares one unchanged-image observation:
headless snapshot b9, the original input controller, two hardware breakpoints
at assertion/unhandled-fatal entry, 180-host-second default deadline, bounded
local logs and guaranteed owned-process cleanup. It plans to read both CPU
stacks/task names, SPI host/lock state and the active field transfer. It does
not patch instructions or single-step the hot path. An intentional diagnostic
termination would never be reported as full-suite completion.

Only Python AST and CLI-help checks were performed. The attempted launch was
rejected **before CreateProcess** because the automatic permission review did
not finish by its own deadline. This is not an unsafe determination. No QEMU,
GDB or controller process was started, no target state was collected, and the
unused host slot was explicitly released to development. No retry was made so
the prepared upstream candidate could proceed. The scaffold remains unverified
and no debugger-derived ownership conclusion is claimed.
