# SPI2 caught at the sprite A2 assertion

15 December 2026. **One instrumented recurrence, original observer and owner
exit 1.** The stopped handler belongs to the display on SPI2. The comparison
read device 0. By the time the VM was stopped, the same host held the idle
sentinel 6. The register evidence selects the path that skipped completion,
subject to normal Xtensa register preservation.

[Sanitized result and hashes](validation/spi-sprite-a2-literal-result-20261215.json)
· [Probe and branch inventory](ESP32_SPI_SPRITE_A2_LITERAL.md)
· [Host contracts and source hypothesis](ESP32_SPI_SPRITE_A2_PREFLIGHT.md)

## Case identity and outcome

The isolated checkout was `c9a4b0c7b83388c9b16f33f5efadd7666b503927`.
Only the preflight documents changed after source `d9fe31944d`. The
PowerManga mode 0 firmware was built from `77b8045e`, ELF `5455f7b4`.
All 35 files matched before and after execution. The observer's 28 arguments
to QEMU matched the actual vector. Only the UART path and QMP endpoint
differed from the failed A2 launch (zero-based indices 19 and 23).
The same Flash, card, ROMs, b9 emulator, single TCG thread, shift 3,
sleep off, full QOA audio, native SD and headless settings were retained.

The original engine-ready check started one loopback debugger through
the existing QMP. The adapter checked the live code and literal and armed
a read watchpoint on 0x400808d0. No guest write, instruction breakpoint,
extra healthy polling or reset-policy change was used. Attach pauses the
VM and the watched data page incurs extra work. The guest schedule cannot
be assumed to match the historical A2 schedule.

Initial menu completed. Game began and the watchpoint stopped CPU 0 before
the assertion-expression load at 0x400841b2. The adapter removed its watchpoint
and resumed. The guest then emitted the exact `spi_intr` line 1023 assertion
once. Game never completed and the returned menu was never measured.
The unmodified observer reported failure. QMP cleanup collected QEMU exit
zero. The owner finished at 12:45:13.451437 UTC after 38.689 host seconds,
without timeout or forced cleanup. All four recorded processes were absent
afterward. No second attempt was made.

## What the stop establishes

Each register read specifies its CPU index. CPU 0 interrupted IDLE0.
The ISR argument in A2 matches only bus_driver_ctx[1]. Both the host
and its lock report ID 1, corresponding to SPI2. CPU 1 was running
`pm_compute` at `xPortEnterCriticalTimeout+12` (0x40089778).
Its caller and the particular critical section are unknown.

| Stopped state | SPI2 display | SPI3 SD |
| --- | ---: | ---: |
| cur_cs in memory | 6 | 6 |
| polling | 0 | 0 |
| device_acquiring_lock / acquiring_dev | both present | both absent |
| lock status | 0x00100000 | 0 |
| in_isr / acq_dev_bg_active | 1 / 0 | 0 / 0 |
| CMD / MOSI_DLEN / SLAVE | 0 / 31 / 0x210 | 0 / 7 / 0x210 |

The SPI2 status has LOCK0 set and no REQ or PEND bits. SLAVE has
TRANS_DONE and TRANS_INTEN set. Those bits alone cannot show whether
the interrupt was routed at that time. Field submission/completion stood
at 1349/1348 with zero recorded errors. The active 256 × 184 transfer
was at stripe 16 with one pending stripe. A display callback can run
before the complete driver handoff.

## Which branch reached the assertion

These offsets and byte checks apply only to the retained ELF. The earlier
SPI observers used other addresses. The relevant Xtensa encodings are in
the pinned model's `target/xtensa/core-esp32/xtensa-modules.inc.c`;
`target/xtensa/translate.c` implements ADDX4 by shifting the first input
left by two and adding the second. `target/xtensa/win_helper.c` describes
register windows on entry and return.

| Address | Operation relevant to this observation |
| --- | --- |
| 0x4008413c | CALL8 to spi_bus_lock_bg_entry at 0x4008558c |
| 0x4008413f | BNEZ A10 to 0x400841ac skips completion on a true return |
| 0x40084142 | The other arm loads the old cur_cs into A6 |
| 0x4008418d | ADDX4 A6, A6, A2 forms the host plus four times the old index |
| 0x40084199 | The completion arm stores the idle sentinel to host + 100 |
| 0x4008419f | The no-return-result branch bypasses the failing comparison |
| 0x400841a9 | The result-publication path calls xQueueGenericSendFromISR via CALL8 |
| 0x400841ac | L32I A8, A2, 100 reads cur_cs |
| 0x400841af | BEQI A8, 6 jumps past the assertion on equality |
| 0x400841b2 | Read watchpoint before the failed arm's first L32R |
| 0x400841be | The unmodified CALL8 reaches __assert_func |

A10 was one, which is consistent with a true background entry but could
also be a queue return value. **A6 is the stronger discriminator.** On
the completion arm, ADDX4 produces a word-aligned value for any old index
because A2 is word-aligned. There is no subsequent A6 assignment before
the comparison. A normally returning CALL8 preserves the caller's A6.
At the stop, A2 modulo four was zero and A6 modulo four was one.
That excludes the ordinary completion-and-publication arm for this
invocation under the stated execution assumptions. This negative test is
stronger than matching a plausible pointer. An old value on the skip path
could accidentally look aligned.

The true entry path in the compiled f440987d overlay disables the route,
finds `in_isr` false, sets it true and returns true. The stopped flag by
itself would not have identified that path. This narrows the immediate
failure to an entry with no previous background completion expected and
an already selected device at the comparison.

## Why the two cur_cs values must stay separate

A8 was zero at the failed branch. The L32R watchpoint precedes the assert
call and does not write A8. The typed memory read after stopping found six.
The comparison and memory sample occurred at different points. At b9,
`accel/tcg/tcg-accel-ops-rr.c` breaks its CPU loop on EXCP_DEBUG,
`system/cpus.c` requests a debug stop and marks the triggering CPU
stopped, and `system/runstate.c` handles the request with vm_stop.
This protocol provides no trace of CPU 1 between the original load and
the global stop. The two observations cannot time the intervening store.

A poll ending on the other CPU is consistent with the sentinel, inactive
polling flag, held device lock and empty background bits. The snapshot
does not directly observe a polling transaction or the writer. In
particular it does not prove the proposed delayed re-enable, a spurious
model interrupt, a guest synchronization defect, or a host timing cause.
Distinguishing those possibilities would require ordering evidence at
release, route enable/disable, polling start/end and ISR entry. No such
trace was taken here.

The historical A2 remains failed without a host snapshot of its own.
A3 remains a separate non-reproduction. No SDK, application, assertion
or model change, performance acceptance or hardware action follows from
this run. Raw logs, local paths and machine state remain excluded.
