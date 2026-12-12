# Prepared SPI reset-policy observer

2026-12-12: after the source-only freeze, one separately released pure transaction passed 20/20 methods, without skips. A later exclusive target release produced [one bounded reset-policy non-reproduction](ESP32_SPI_RESET_PAUSE_RESULT.md), with no fatal or capture-path exercise. [Exact pure result](validation/spi-reset-pause-pure-contracts-20261212.json), [original source/input receipt](validation/spi-reset-pause-prepared-20261212.json). No further case is released. This implements only the host boundary proposed by the [source audit](ESP32_SPI_RESET_PAUSE_SOURCE.md); it changes no existing observer, original controller, guest, driver, SDK, model, defaults or board state.

`tools/observe_spi_reset_pause.py` wraps the existing original full functional runner. `tools/test_spi_reset_pause.py` contains 20 pure contract methods, with real socket creation and process launch forbidden inside tests. Source `73a4e0f83550dd1f8b1d9ad34d407cbfc682d1e2` was frozen before its single test transaction. That transaction exited zero in 0.307069 host seconds under an external 35-second cap; all 22 pinned files were rehashed unchanged. Pure transport tests establish neither real reset interception nor captured firmware ownership.

## Image, launch and bounds

The same hot99 application source `cbe64592e0a33c27d8fb2b8e33d1225beb7e5354`, ELF `b271ffbd6b04eeab7463e5e6ee2c970ce4d3a78bc9a9d43e5afe0e525a9496d5`, Flash `2e4515e8ecd6a762c59a78369e686a154c31e7b53e74216046008e64a4a7d652` and b9/source `204c719d65cdc8892dcbd2143a9d217d89a6c104` remain frozen. The ignored plan pins 22 files, replacing only the earlier adapter/contract roles. The other 20 frozen inputs were rehashed unchanged during preparation.

The original runner argv is copied from the first failure, changing only state-directory. The constructed QEMU argv must match its pinned reference after normalizing only UART/QMP case-local endpoints. The actual child adds exactly:

```text
-no-reboot -action shutdown=pause
```

Existing reset-policy flags are rejected, not duplicated or overridden. Debugger/bootstrap/one-instruction flags are rejected; there is no GDB connection, `-S`, execution breakpoint, stepping or guest write. Both original and actual child vectors will be saved separately. Reset-policy setup does not add the page-wide breakpoint behavior from the [completed Z1 case](ESP32_SPI_ASSERT_STOP_RESULT.md). Host launch/receipt work still prevents a claim of perfectly identical scheduling.

Bounds are 1,400 seconds for the body, 1,410 inclusive for the owner, 10 for owned-tree cleanup, and **15 total for first-fatal observation**, including at most 5 seconds of shutdown-status waiting. One future invocation, no automatic repeat or baseline. Actual owned process IDs and observed UTC timestamps will be saved; independent process-creation/terminal checks remain part of the released run's handoff.

## Fatal boundary and evidence

The original UART predicate executes first. No healthy-guest status polling or new QMP connection is added. Only its first RuntimeError starts observation; the same exception object is rethrown. A single wrapper serializes the original QMP connection and restores socket timeouts, including an original timeout of None.

Before the old typed reader's `stop`, the adapter requires and saves `query-status` with `running=false,status=shutdown`. It waits only within the post-fatal budget. Running, ordinary paused, malformed/incomplete or late status must not qualify. Without a verified shutdown state it performs no typed capture. With it, the unchanged reader captures normal internal DRAM/DWARF-bound SPI host, lock, current-task and field/transfer state. No MMIO surface is added. Original and resulting runstate labels are stored separately.

Shutdown-not-observed, status observer error, complete/partial capture and capture observer error are distinct. Receipt failure or controller-finally failure must not replace an already witnessed original fatal. A fatal remains failed even if cleanup returns zero. A healthy original report and strict original QMP quit may yield only **bounded reset-policy non-reproduction**, never firmware acceptance.

The phase is post-panic/pre-intercepted-reset **under the configured policy**, not the failed-CALL8 seam. A non-panic predicate failure has a separate unproven phase label. An earlier CPU1 subsystem reset, guest panic cleanup, cache/clock/peripheral changes and missing asynchronous reset-reason evidence remain explicit. Existing reset-marker invalid/unproven ownership rules are preserved, not upgraded by a shutdown label. No `cont` releases the snapshot. The original `581cc9d` failure and `ec4b1d8` instrumented non-reproduction are retained.

## Prepared local commands

The ignored plan is `.build/spi-hot99-reset-pause-source-01/plan.json`; future output is fresh `.build/spi-hot99-reset-pause-01`. Raw UART, memory, logs, full arguments and binary inputs remain local.

```text
<pinned IDF Python> -B tools/observe_spi_reset_pause.py --plan .build/spi-hot99-reset-pause-source-01/plan.json
<pinned IDF Python> -B tools/test_spi_reset_pause.py
```

The second command was executed exactly once in the separately released pure transaction. The adapter was later invoked once with `--execute` under its own exclusive release; the resulting preflight and diagnostic are recorded separately. No additional test or target follows automatically from either result.
