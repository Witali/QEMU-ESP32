# SPI post-panic reset-pause source audit

2026-12-12. **Source/report only: no implementation, tests, new launch or execution grant.** The completed Z1 run remains [an instrumented non-reproduction](ESP32_SPI_ASSERT_STOP_RESULT.md); its page-wide one-instruction TB effect and the original failure remain explicit. [Exact source/input receipt](validation/spi-reset-pause-source-20261212.json).

At pinned model source `204c719d65cdc8892dcbd2143a9d217d89a6c104`, the proposed policy is supported:

```text
-no-reboot -action shutdown=pause
```

It is equivalent to `-action reboot=shutdown,shutdown=pause` (or the two legacy flags `-no-reboot -no-shutdown`). It needs no GDB connection or execution breakpoint. It could preserve healthy execution more closely than the Z1 case, but a future outcome would still be a diagnostic, not stability or model-exoneration evidence.

## Exact interception path

`system/vl.c:3373-3379` maps the legacy flags to the action settings. `qemu-options.hx:4733-4755` declares the settings and their combined example; `system/runstate-action.c:24-45` applies them.

`system/runstate.c:627-642`, `qemu_system_reset_request`, converts a reset to a shutdown request when reboot action is shutdown **unless the reason is `SUBSYSTEM_RESET`**. It then stops the current CPU and notifies the main loop. The main loop at lines 782-805 emits shutdown and calls `vm_stop(RUN_STATE_SHUTDOWN)` under shutdown=pause. That path does not enter `qemu_system_reset`/the registered SoC reset handlers. Normal RAM is not reinitialized by this interception path.

The ESP32 RTC CPU reset outputs connect to `esp32_cpu_reset` (`hw/xtensa/esp32.c:112-123`, wiring 408-414). CPU0 requests use `GUEST_RESET`, CPU1 requests deliberately use `SUBSYSTEM_RESET`, with a comment explicitly preserving CPU1 reset under `-no-reboot`. DPORT APP CPU reset is wired to the same CPU1 path (341-342). `esp32_dig_reset` (102-109) and timer system-reset callbacks (140-150) request `GUEST_RESET`; timer CPU-reset callbacks (126-137) use the same CPU0/CPU1 distinction. Timer stage reset actions pulse those outputs in `hw/timer/esp32_timg.c:563-586`. RTC reset-cause/request bookkeeping and selected trap-state changes occur before policy interception; the state is not wholly untouched.

`esp32_soc_reset` (153-210) contains CPU/peripheral reset operations, but the intercepted request does not call it. This does **not** prevent an earlier CPU1 subsystem reset or earlier guest peripheral-register writes. Subsystem resets are expressly exempt in `qapi/run-state.json:88-91`.

## What a stopped snapshot would mean

The frozen image config selects `CONFIG_ESP_SYSTEM_PANIC_PRINT_REBOOT=y`, delay zero. Local pinned SDK source has `panic.c:486-487` print Rebooting and call `panic_restart`; `port/panic_handler.c:319-327` chooses digital reset for a cache-error condition, otherwise `esp_restart_noos`.

For the ordinary ESP32 path, `port/soc/esp32/system_internal.c:73-160` disables interrupts, resets and stalls the other CPU, disables caches, changes peripheral/clock state, then requests final CPU resets. If the panic runs on CPU0, the earlier CPU1 reset is exempt and can already have destroyed that CPU's execution context before the intercepted CPU0 request. If the panic runs on CPU1, its first other-core CPU0 reset can be intercepted earlier. The actual panic core and path must be recorded, not guessed from this source audit. The cache-error digital path has different preceding work (`port/esp_system_chip.c:24-61`).

The SDK writes SPI2/SPI3/SPI-DMA reset bits before the final reset. In exact b9, `hw/misc/esp32_dport.c:183-187` stores that DPORT register and propagates **only I2S0 reset**, not those SPI resets. Thus neither hardware-faithful SPI cleanup nor pristine pre-panic peripheral state can be inferred. No model change follows from this source observation.

The defensible phase is **post-panic, before the intercepted QEMU reset handler**, not the failed-CALL8 seam and not proof of preceding driver ownership. RAM structures may survive, while CPU contexts, cache/clock/peripheral state and lock/task relationships may already have changed. Keep the existing reset-marker invalid/unproven interpretation for pre-fatal ownership; a separate phase receipt must not silently relabel that evidence as valid.

## Bounded future control, not implemented

One possible separately reviewed control would clone the original unchanged image/controller/arguments, remove all GDB bootstrap flags and add only the reset-policy flags. The original controller contains no intentional reset request; its normal CPU1 bring-up is exempt. Initial machine reset directly calls `qemu_system_reset(SHUTDOWN_CAUSE_NONE)` in `hw/core/machine.c:1689`, rather than this guest reset-request policy. The board reset-button path is distinct and excluded.

On the existing first-fatal UART predicate, a narrow adapter could use the **same original serialized QMP** for a bounded post-fatal wait for `query-status` to report `running=false,status=shutdown`. It must record that status **before** the old capture reader sends `stop` (which could change the runstate label). If shutdown is not observed within the capture budget, record an unqualified phase, never assert reset suppression succeeded. The current QMP client discards asynchronous events; a cause-specific SHUTDOWN event is not currently retained and must not be invented from `query-status` alone.

Only then would the existing normal-RAM/declared-MMIO reader capture separately and rethrow the unchanged original fatal. No `cont` should release a shutdown snapshot to continue reset/boot. `monitor/qmp-cmds.c:43-47` explicitly sets shutdown action to poweroff for QMP `quit`, so the existing strict completed-run quit path can still terminate a healthy case normally. A fatal remains failed even if cleanup exits zero. No repeats, source/model/SDK changes, physical trial or acceptance follow automatically. This audit grants neither that adapter implementation nor its execution.
