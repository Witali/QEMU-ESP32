# Ordinary control02 fatal-snapshot source freeze

2026-12-13: **prepared source only; no tests, preflight execution or target
launch**. Independent source review and the root owner's separate serial
release remain pending. This continues the existing SPI diagnosis branch;
it changes no PowerManga file, firmware, SDK, emulator model or installed file.
The [source receipt](validation/spi-ordinary-control02-source-20261213.json)
records all 22 raw-file hashes and the exact local plan hash.

## Preserved failures and source binding

Both original full40 cases pass. Ordinary control01 fails at the initial menu;
ordinary control02, now using explicit single TCG/shift3/align-off/sleep-off,
completes one 20.013-second menu window and fails during game capture. Both
retain the same spi_intr:1023 assertion and idle-task backtrace. The new
493-block ZX0 substitution is not required for this control-image failure.
There is no complete game-speed comparison or identified fault owner.

Runtime source is `f177174be08ec91fffa630a49af20b0af126ae2e`; ELF is
`5b7dbb611cbbbff13f4dff60222324b90cf8b2afef5aac40c452f33286cc85dc`.
The untouched ordinary observer is source
`6fef12186155b504a22b604a46e7a40948018d46`, raw-file SHA256
`151f48a5043c0f2045ff4d836545764f276fe8dc0942f4c4d955b57a139f626f`.
The receipt separately binds Flash, SD, b9 executable/source204c719, Python,
the imported application helpers and the original failure/launch receipts.
Private absolute paths and complete retained vectors remain in the ignored
local plan, not this source report.

## Minimal adapter and unchanged oracle

`tools/observe_spi_ordinary.py` imports the frozen ordinary controller without
calling its main during import, then temporarily intercepts its Popen, QMP
factory and existing UART predicate. The original predicate executes first;
only its first panic/assert/abort RuntimeError starts capture. A bare rethrow
delivers the same exception to the unchanged ordinary REPORT/exit1 path.
The ordinary file and its checked predicates are not patched or relaxed.

The adapter reuses `observe_spi_reset_pause`'s shared QMP/deadline, reset-phase
capture and owner, plus the unchanged `observe_spi_curcs` typed ELF reader.
The shared owner has only an optional entrypoint and validated-plan deadline
parameters; existing plans still require their original 1400/1410 bounds.
Owner timing now includes preflight. Its worker inherits the body deadline.
The ordinary adapter accepts exactly 180/190/15/5/10 seconds for body,
inclusive owner, fatal observation, shutdown-status wait and cleanup.

Only `--output` changes in the original ordinary CLI. Constructed QEMU argv
must equal control02 after normalizing only fresh UART and loopback QMP
endpoints. The actual child appends exactly:

```text
-no-reboot -action shutdown=pause
```

No debugger, initial pause, breakpoint, healthy-state polling, guest write or
second QMP client is introduced. The observer explicitly reads
`uart-private.log`; it does not use the older helper's `uart.log` default.

Before the legacy typed reader sends stop, the same QMP must report
`running=false,status=shutdown` within the nested five-second limit. Capture
uses only the exact ELF-derived SPI2/SPI3 host/lock, field/active-transfer,
two CPU register and 16-byte current-task-name whitelist. Internal DRAM reads
remain bounded; no RAM image, NVS or MMIO dump is added. Partial capture,
missing shutdown, observer error and original fatal remain distinct. An
observer or receipt error cannot turn the original fatal into a pass.

## Reviewable local plan and bounds

Local plan: `.build/spi-ordinary-control02-source-20261213/plan.json`.
Fresh owner output: `.build/spi-ordinary-control02-reset-pause-01`.
Fresh ordinary output: the frozen control02 build's
`ordinary-spi-reset-pause-01`. The original outputs remain untouched.

```text
<pinned IDF Python> -B tools/observe_spi_ordinary.py --plan .build/spi-ordinary-control02-source-20261213/plan.json
```

That command would perform input/layout preflight only; **it has not run**.
Only the root's separately reviewed invocation with `--execute` may start
the single owner/worker/QEMU case. No automatic repeat or candidate follows.
The existing owner handles its process tree and records actual vectors and
process IDs. Independent creation/terminal checks remain the execution
owner's responsibility. Raw UART/register/task captures stay local/ignored.

## Interpretation limits and remaining work

The phase is post-panic/pre-intercepted-QEMU-reset under the configured
policy. Earlier CPU1 reset, guest panic cleanup and cache/clock/peripheral
changes may already have occurred. A reset marker invalidates pre-fatal
ownership; its absence leaves it unproven. Shutdown status does not observe
the reset-request reason or the preceding interleaving. No cont resumes a
snapshot. Existing failures and the earlier reset-policy non-reproduction
remain retained; this preparation is neither a repair nor speed/stability,
physical or audio-continuity admission.

Next: independent exact-source/plan review, then root decides whether to
release this one serial case. There are zero new test or target results.
