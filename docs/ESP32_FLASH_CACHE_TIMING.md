# Classic ESP32 approximate Flash-cache timing

Validation checkpoint, 30 December 2026. The pure module passes nine ordinary
and nine NDEBUG native cases. The combined QEMU build with RGB/GDMA fixes has
passed independent collection; **enabled-cache integration remains unqualified**. The
[source audit](validation/esp32-flash-cache-source-20261229.md) identifies the
installed runtime and immutable baseline. This branch does not replace it.

The [30 December source synchronization review](validation/esp32-flash-cache-source-sync-20261230.md)
records the combined RGB/GDMA authority. Earlier N1 results retain their
original frozen source. The [B1 result](validation/esp32-flash-cache-build-20261230.md)
qualifies the exact assertion-enabled build, while the
[R1 prefix](validation/esp32-flash-cache-r1-prefix-20261230.md) accepts the four
native positives and preserves an empty-filter setup negative. Cross-model
runtime regressions are incomplete. The [A1 accounting observation](validation/esp32-flash-cache-accounting-a1-20261230.md)
closed naturally with two declared actors and two observed pinned Windows
console helpers; its strict role classification remains false. Independent
post-run collection accepts that preserved negative and closure. This finite
stage is closed and the lane is paused; later runtime families remain unrun.

## Selection

The source adds these machine properties:

| Property | Meaning |
| --- | --- |
| `flash-cache-timing=off` | Default. Existing fast and estimated-cycle execution retain their selections. No optional cache storage, counters or new translated helpers. |
| `flash-cache-timing=esp32-approx-v1` | Explicit approximate resident-tag and blocking-refill model for classic ESP32. |
| `flash-cache-refill-ns=N` | Required only with that model: integer 1 through 1,000,000,000 virtual ns per cold 32-byte line. There is no calibrated or implicit refill default. The bound is an implementation parameter limit, not a physical range claim. |

The new model requires `cycle-timing=on`, two cores, TCG `thread=single`, a
Flash MTD drive and no PSRAM. Existing cycle-mode rejection of icount, replay
and migration remains. Unknown names, missing/unused service duration,
unsupported combinations and runtime property changes fail explicitly.

The intended option fragment, **not a qualified launch recipe**, is:

```text
-M esp32,cycle-timing=on,flash-cache-timing=esp32-approx-v1,flash-cache-refill-ns=N
-smp 2 -accel tcg,thread=single
```

Keep the reviewed firmware/ROM, storage, audio, display, networking and closure
settings of the actual fixture. Do not append this to the earlier icount BLE
probe and treat its virtual measurements as comparable hardware times.

## Defined approximation

Each CPU has one shared instruction/data tag pool: 512 sets, two ways,
32-byte lines, hence 32 KiB represented capacity. Only tags and replacement
metadata are allocated on the host; no new guest buffer/SRAM reservation is
created. Physical line modulo 512 selects the set. Two-way LRU chooses the
victim. Geometry follows the TRM; indexing, replacement, zero extra hit cost,
unified physical-alias treatment and normal independent per-core SRAM pools
are explicit approximations, not silicon-qualified details.

Instruction fetches and ordinary translated loads (including literal and
floating-point loads using that path) consult the model at execution, including
TB reuse. Stores/atomics, cache-op probes and special OCD data transfers are
outside refill coverage. Such paths retain baseline behavior. They do not
gain fabricated successful Flash accesses or modified security checks.

The resolver checks CPU permissions without a probe read and confirms the
actual FlatView MemoryRegion. This excludes internal ROM, IRAM and RTC RAM
overlaid on the instruction window. It consults a separate snapshot of the
MMU mapping actually copied into the ROM-device backing, not a newly written
but unapplied entry. A crossing MMU page is split and resolved independently,
including noncontiguous physical mappings. Invalid/disabled/non-Flash accesses
take the ordinary baseline path, with no invented successful refill.

A miss reserves declared service on one FIFO Flash-refill server shared by
the cores. Same-time arrivals use the existing coordinator's deterministic
dispatch order. A two-line access can reserve two service intervals. A peer's
cache hits and internal work can proceed during service. This is cache-refill
contention only, not a complete Flash/SPI/DMA arbiter.

The instruction suspends before register or load effects. A stable request ID
and per-instruction fetch/data progress prevent a retry from reserving or
charging the same segment twice. A newly entered instruction, including an
interrupt handler, gets a distinct access identity. Pending line installation
is completed on a later model access once service is due; each core is blocked
from another miss until its own service deadline.

Service deadlines use absolute integer virtual ns. The scheduler resumes on
the first CPU edge at or after the deadline, recomputing against current CPU
Hz at every scheduling turn. It still visits earlier timer deadlines; CCOUNT
and CCOMPARE use the existing common phase. An IRQ can become pending during
service, while the stalled core takes guest instructions/handlers after its
refill boundary. This is the declared blocking model, not a claim about all
silicon interrupt-entry details. No host sleep creates the latency.

The mode uses one-instruction grants and disables the existing paired/solo
grouping shortcuts only while selected. This intentionally favors a reviewable
pre-effect contract over throughput. Existing `cycle-realtime` pacing remains
an independent host cap; it does not supply modeled service time.

Explicit flush, CPU reset and applied backing refresh invalidate the core's
timing tags. A backing refresh conservatively flushes the whole core pool.
Simple disable/re-enable with no changed backing preserves hot tags but
cancels a suspended request. Cancelled/invalidated service reservations remain
occupied, so cancellation cannot make the peer's service overlap. Baseline
flush DONE/debug-state/fault/register behavior stays synchronous and unchanged.

Read-only QOM counters exist only when enabled, at `/machine`:

- `flash-cache-hits-pro`, `flash-cache-misses-pro`, `flash-cache-wait-ns-pro`.
- Corresponding `-app` counters.

Hits/misses count line observations, not instructions or MMU pages. Wait ns
includes queue and service time. These are lifetime model counters, retained
across invalidations/reset; they are not physical measurements.

## Fidelity and compatibility limits

Refill service is an explicit constant parameter. Flash clock, DIO/QIO,
command/address/dummy phases and sampling do not silently change it. The model
does not cover prefetch, SRAM-pool multiplexing, PSRAM, cache-op effects,
explicit SPI transfers, DMA, cache-disabled stall accuracy, or a complete
microarchitectural pipeline. Existing `lx6-estimate-v1` CPU costs also remain
uncalibrated. Hardware calibration needs matched clock/mode/configuration,
independent cache-pressure/fetch/data tests and held-out kernels.

The optional path does not change Flash payload bytes, decryption/security
algorithms, guest address maps, existing illegal-access values/IRQs, CPU clock
sources or ordinary CCOUNT calculations. It adds timing metadata alongside
those functional paths. Host TLB/TB residency is never used as a guest-cache
hit oracle. Neither functional QEMU passes nor this model could alone accept
physical BLE dispatch latency or the neighboring IRAM relocation.

Source contract review for this candidate:

| Boundary | Reviewable source constraint |
| --- | --- |
| Default off | No translator edit; existing timing helpers are already gated by `cycle-timing`. New tag/map state is allocated only for the new selection. Ordinary fast execution receives no new per-access helper. |
| Existing cycle mode | Existing grouping and multi-thread support remain when the new selection is off. New selection alone uses one-instruction grants and rejects multi-thread TCG. |
| Shared Xtensa build | Cycle integration uses a resolver callback, not a link dependency on the classic DPORT implementation; non-ESP32 Xtensa configurations need not link that device. |
| Other ESP chips | Only the classic ESP32 machine registers these properties. No C3/S3 register, reset, clock or IRQ code is edited. Actual compatibility regressions remain required. |
| Required behavior | New calls, parameter/overflow/error checks, transitions and tests use ordinary always-on code, including under NDEBUG. |
| Ownership | DPORT owns optional tag/applied-map storage; the exact initialized machine object owns optional instruction-progress state. Its identity must match before the finalizer frees global execution state; destroying another ESP32 object leaves the active model intact. Installed binaries and other worktrees are untouched. |

## Validation status

Source review retained a negative at `dae6b5e69e`: the original machine
finalizer freed global optional state without checking object ownership.
QOM temporary instances can therefore disable an active model in that source.
The correction records the initialized owner and checks its identity before
freeing execution state. This is a source correction, not a runtime pass.
The pure-module tests do not exercise QOM finalization; the later integration
oracle must do so while model counters remain observable and advance.

The separately admitted N1 family passes all nine explicit-check pure C cases
in ordinary and NDEBUG builds, with natural child/EOF/reader/Job closure and
complete unchanged inputs. See the [source-bound result](validation/esp32-flash-cache-native-20261229.md)
and [finite validation proposal](plans/ESP32_FLASH_CACHE_VALIDATION.md).
The combined-tree [B1 offline build](validation/esp32-flash-cache-build-20261230.md)
has passed independent source/product/configuration/closure collection with
assertions enabled. The first R1 family then passed the cache/timing/RGB/GDMA
native units and stopped on zero selected C cases. Corrected Windows selectors
and the separately admitted Job accounting diagnostic precede the remaining
runtime family. A1 completed collection but retained a strict role-classification
negative; no device/model failure is inferred from either setup boundary.
Integrated functional equivalence, pre-effect behavior,
timer ordering, cross-model compatibility and host overhead remain **unqualified**.
