# Exact SPI assert-call diagnostic result

2026-12-12: **one bounded instrumented non-reproduction**, no fault-ownership witness. The original selective-LZ4 failure remains preserved and open. [Exact sanitized receipt](validation/spi-assert-stop-result-20261212.json), [frozen source plan](ESP32_SPI_ASSERT_STOP_PLAN.md).

The unchanged application source `cbe64592e0a33c27d8fb2b8e33d1225beb7e5354`, ELF `b271ffbd6b04eeab7463e5e6ee2c970ce4d3a78bc9a9d43e5afe0e525a9496d5`, Flash `2e4515e8ecd6a762c59a78369e686a154c31e7b53e74216046008e64a4a7d652`, SD and pinned b9 model were run once through source `4be01c23c55131eb9e34d6be7e445b2f6171b4bb`. All 22 source/input pins were rehashed unchanged afterward. No baseline, repeat, source/model/SDK/board change or publication followed.

The admitted owner ran from 17:25:36 to 17:30:28 UTC, within its 1,400-second body/1,410-second inclusive owner limits; recorded owner interval was 290.611861 seconds. The original controller reported **40/40 true predicates**, all 42 levels, 14 guardians, 17,152 progression updates and the 140-frame ending, followed by strict QMP/controller/owner exit zero. This remains an instrumented functional outcome, not general firmware acceptance, real-time timing evidence or a stability claim.

The actual initial pause, GDB connection, exact Z1 bootstrap and resume succeeded. RSP ended with `W00`. `stop_seen`, `trigger_verified`, `capture_qualified` and `firmware_fatal_seen` were all false. No `assert-stop` folder exists: there is no captured assert state to interpret. The original constructed argv had 28 elements; the actual child had those arguments plus only `-S`, `-gdb` and its local endpoint. Both vectors and the original report remain ignored/local and are pinned by the receipt.

The shell, owner, worker and QEMU creation identities were independently witnessed. The exact four PID checks at 17:30:47 UTC found all absent, with no forced cleanup and no remaining owned executable workload. The exclusive host slot was explicitly released before evidence packaging.

## Instrumentation qualification and next discriminator

The exact b9 source is `204c719d65cdc8892dcbd2143a9d217d89a6c104`. It proves a concrete instrumentation difference, not why this attempt did not fail:

- `accel/tcg/tcg-accel-ops.c:131-145` installs a Z1 execution breakpoint as `BP_GDB` on **both CPUs**.
- `accel/tcg/cpu-exec.c:320-383` treats a different PC on a breakpoint's page specially: `CF_COUNT_MASK` becomes one, with `CF_NO_GOTO_TB | CF_BP_PAGE`. `target/xtensa/cpu-param.h:12` sets `TARGET_PAGE_BITS=12`. Thus the breakpoint at `0x4008431e` changes healthy-code TB granularity throughout `0x40084000..0x40084fff`, including SPI/nearby code, even though no instruction bytes are patched and no RSP step command is used.
- `cpu-common.c:389-417` inserts metadata; it does not itself establish an identical instruction/event schedule. The debug-stop path also flushes TBs in `gdbstub/system.c:174`.
- `gdbstub/system.c:84-107` calls `vm_stop(RUN_STATE_PAUSED)` when a debugger connects. Its TCP server setup at lines 357-361 uses `wait=off`: starting with `-gdb` but without `-S` can allow the original startup to run before attachment, but connecting later still pauses the VM.

Attaching and installing the same exact Z1 only after the existing movie-start UART marker would therefore be a **closer-startup control**, not an uninstrumented run. It could preserve the earlier boot and driver-init interval more closely; it would still pause at attach, perturb host scheduling, and retain one-instruction TB behavior on the same SPI code page during gameplay. The marker would be read from the existing UART file, without new healthy-QMP polling. A missed early fault or a non-reproduction would need separate classification. No such variant was implemented or executed, and no prediction that it would reproduce or suppress the failure is justified.

A stronger preceding-interleaving observation would require a separately authorized firmware/SDK diagnostic, rather than indefinite unchanged-image repeats. A bounded, per-core fixed event ring could record ISR entry/decision, queued completion publication, polling acquire/start/end and lock release with CPU/task/device/transaction identity. It must avoid printf, waits, allocation and new ownership barriers in those paths. Its altered firmware and tracing overhead would remain explicit, with the original uninstrumented image retained. The present snapshot cannot distinguish `bg_entry` skipping a post-transaction step from another core changing `cur_cs` later; neither the assertion alone nor the current `in_isr` value proves either history. This is a source-only design boundary, not an SDK patch or a new execution grant.
