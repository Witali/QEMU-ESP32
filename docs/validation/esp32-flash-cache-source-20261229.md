# Classic ESP32 Flash-cache source audit and finite next-step proposal

Date: 2026-12-29. Scope: read-only source and metadata audit. No compiler,
SDK, metadata-executing helper, benchmark, QEMU guest, device, serial, Flash,
SD operation, runtime replacement, global tool update, fetch or push ran.
No emulator malfunction was asserted or reproduced.

## Identity and evidence boundary

The installed executable `C:/Work/QEMU-ESP32/bin/qemu-system-xtensa.exe`
was read and SHA-256 verified as
`046c15751633d1336e8d7599d22566bfbd09562f061d0753abbae58c0d183bd1`.
It is 74,024,752 bytes. The installation journal and receipt bind this
executable to implementation source
`97fd0505fa481ebbabfcee2df3d2b3e6069ffd8c` (abbreviated **S** below),
not the later installation/documentation commit. The marker agrees.

The clean primary checkout was on `main` at
`d21b4bcba6453b3f12d22bf254282f800f6c749f` during inspection. There were
26 registered worktrees. Existing worktrees and their branches were read,
not modified. `/.worktree/` is present in committed root `.gitignore` and
`git check-ignore` confirms it is effective. No task branch was created.

At that main snapshot, `git diff S HEAD` is empty for the eight principal
implementation files listed below, including the translator and clock helper.
This comparison does not equate the entire newer main tree with the installed
binary. Any later implementation must re-pin and review its actual base.

| File at S | Immutable Git blob |
| --- | --- |
| `hw/misc/esp32_dport.c` | `d41d289fcab2f2db73ccab177b9048bfaf0a04e6` |
| `include/hw/misc/esp32_dport.h` | `2d62949ca9c51a3b5847bc54f50d69c32945c32f` |
| `hw/xtensa/esp32_cycles.c` | `be5842fc11cb7815b30bd7c6c5532ede115e1c74` |
| `hw/xtensa/esp32_timing.c` | `ecf98b94878766907767fb3af911928e836e7c78` |
| `hw/xtensa/esp32.c` | `9aedaa869383c0f3b0311cbb31f8a00690fc9ae0` |
| `target/xtensa/translate.c` | `402d992f3c47056ea38388212cde8b1e70f0f435` |
| `target/xtensa/op_helper.c` | `04040e4ca68ae38e59924ae6bdb09cab3083c5ca` |
| `hw/ssi/esp32_spi.c` | `63f5fe8780633fe398a6d979b59c278efedba1c1` |

Inspect a source anchor with `git show S:path` using the full S above;
all line references in this report use that revision. Local journal inputs
were `AGENTS.md`, `docs/BRANCHES.md`,
`docs/QEMU_RUNTIME_INSTALLATION_20261227.md`,
`docs/validation/runtime-installation-20261227.json`,
`docs/ESP32_XTENSA_TIMING_AUDIT.md` and `docs/ESP32_CYCLE_TIMING.md`.
The older timing audit has a different executable/source identity and is
historical context, not proof about this installed runtime.

The neighboring immutable analysis at PowerManga commit
`d2abc80175ec05f715671345758bf675a3f3a308`,
`docs/validation/ble-iram-task-flash-latency-source-20261229.md`, was read.
Only source analysis and whitelisted launch/closure metadata were inspected;
no firmware payload, raw UART, identifiers, backups or service data were read.

## Hardware reference and separate units

[ESP32 TRM v5.9, section 3.3.4, printed page 71](https://documentation.espressif.com/esp32_technical_reference_manual_en.pdf#page=71)
was independently checked: each CPU has a 32 KiB external-memory cache,
32-byte blocks and two-way associativity. Thus the ordinary per-core
geometry is 1,024 lines in 512 sets. The section also describes SRAM pool
multiplexing; assuming independent per-core pools needs an explicit scope.

[Section 4.3.2.2, printed page 83](https://documentation.espressif.com/esp32_technical_reference_manual_en.pdf#page=83)
specifies 64 KiB Flash MMU pages. A mapping page is not a cache line.
The cited sections do not supply a universal cache-miss duration or a
verified replacement/indexing algorithm. Exact refill time cannot be derived
from Flash frequency alone. Command/address/dummy/data phases, configuration,
arbitration and other effects need their own evidence.

## Source-bound findings

| Aspect | Actual implementation at S | Classification |
| --- | --- | --- |
| Flash address mapping | `esp32_dport.h:15-20,28-51`: 64 entries per region, 64 KiB each, 8-bit physical page plus invalid bit, separate tables per CPU and instruction/data window. `esp32_dport.c:47-58,120-130,240-250` reads/writes those tables. | Functional subset; page size agrees with the Flash MMU. |
| Mapping coverage | Header `:46-48` explicitly limits the model to the first 4 MiB window and leaves other instruction ports TODO. `esp32_dport.c:465-470` establishes DROM at `0x3f400000`, instruction window at `0x40000000`, and PSRAM at `0x3f800000`. `esp32.c:389-407` overlays each CPU's views. On-chip memory overlays take precedence where applicable. | Partial mapping coverage; not the complete hardware MMU/PID space. |
| Backing storage | `esp32_dport.c:266-298` copies every changed valid mapping page with `blk_pread(..., 65536, ...)`; invalid entries receive a fill word. It then calls `memory_region_flush_rom_device`. `:439-441` allocates a 4 MiB ROM-device backing per window. | Eager host backing synchronization, not demand cache-line refills. |
| Enabled read/fetch path | `include/exec/memory.h:1634-1660` documents ROM-device reads as RAM-backed. DPORT cache operations `esp32_dport.c:383-387` provide no read callback. | Ordinary mapped reads/fetches use the backing; there is no per-access DPORT hit/miss lookup. |
| Enable/disable and masks | `esp32_dport.c:307-329` enables/disables memory regions using CACHE_ENA and DROM0/IRAM0/DRAM1 masks. Re-enabling synchronizes pages marked changed. | Functional access control; no timed cache-on/off transition. |
| Flush | `esp32_dport.c:187-229,300-305` marks all mapping entries changed, refreshes both Flash windows and sets DONE in the same control write. `:102-106` always reports an idle cache debug state. | Functional synchronous refresh approximation; no hardware flush duration or resident-line invalidation state. |
| Illegal access | `esp32_dport.c:346-357,372-380,390-393` has fallback read fill values, status and shared IRQ; `esp32.c:393-397` places fallback below enabled backing. Invalid enabled MMU pages are filled by `:283-287`, so this is not a general per-access invalid-page fault implementation. MMU_IA_CLR is defined in the header but has no write-side special handling. Reset paths call the clear routine. | Partial fault/status behavior. Full hardware fault/stall semantics are not established. No new defect claim. |
| Capacity/tags/ways/replacement | `Esp32CacheState` and `Esp32CacheRegionState` contain mapping/control/backing state, not 1,024 resident lines or tags. The separately allocated `esp32.icache0/1` regions (`esp32.c:342-348`) are RAM, not resident-cache controllers. | Hardware capacity/conflict/replacement behavior absent from the ordinary mapped path. |
| Generic accounting library | `esp32_timing.c:126-205` implements set/tag lookup, approximate LRU, line crossings and hit/miss costs; `:329-346` provides per-core invalidation. `esp32_timing.h:87,104` requires caller-resolved physical addresses and explicitly labels replacement approximate. | Real reusable accounting capability, with synthetic tests; not itself connected Flash behavior. |
| Active estimated-cycle profile | `esp32_cycles.c:97-119` uses `lx6-estimate-v1`, placeholder geometry 1 set/1 way/32 bytes, zero-initialized `cached=false` regions and no covered FLASH entry. `:346-350` classifies every fetch as ROM and uses the guest PC; `:465-468` classifies non-MMIO data as SRAM using the guest address. | Existing opt-in CPU estimate has flat Flash fetch/data costs; the generic cache model is not activated for Flash. |
| Runtime hooks | `translate.c:1002-1020` emits issue accounting on execution, explicitly including cached TB execution. Ordinary load/store `:1733-1747`, literal-load and selected OCD paths have address hooks. The S32C1I translator at `:2303-2315` has no address hook. `esp32_cycles.c:299-336` also has an optimized retirement path that must be reviewed before adding any new cached region. | Suitable candidate integration points for ordinary reads; translation-time fetch accounting alone would be incorrect. Atomic/peripheral access needs separate coverage, not an inferred hook. |
| SPI modes/clock | `esp32_spi.c:495-509` handles explicit SPI read commands and mode/dummy configuration. `:611-625` times only opt-in USER transactions; ordinary commands complete synchronously. `esp32.c:1068` attaches machine sdspi timing to SPI3. DPORT fills at `esp32_dport.c:289-290` read the block backend directly, bypassing this SPI path. | Functional command handling exists; it does not impose Flash-cache refill wait states or DIO/QIO-dependent refill delays. SDSPI wire timing is a different feature. |
| Shared Flash contention | Per-core backing refreshes independently read the same block backend. No cache-miss request queue, Flash-interface occupancy or refill arbiter is present in the audited mapped-access/cycle paths. DRAM bank arbitration in `esp32_cycles.c` is unrelated. | Dual-core cache-refill contention absent; host serialization is not a hardware arbiter. |

The Xtensa core header's `XCHAL_ICACHE_SIZE=0`, `XCHAL_DCACHE_SIZE=0`,
four-byte line constants and one-way definitions (`core-esp32/core-isa.h:210-216,259-260`)
describe the CPU overlay, not the ESP32 external DPORT cache. They cannot be
used to conclude that the SoC has no external cache, or to select its geometry.
Generic Xtensa cache op translators (`translate.c:1582-1589,1652-1661`) issue
a memory probe / instruction-TLB hit test; they are not a DPORT refill model.

QEMU's software TLB and TB caches are host implementation mechanisms.
For example `accel/tcg/cpu-exec.c:252-283` reuses host translated blocks by
PC, flags and execution context. A TB hit/miss neither implies nor measures
a 32-byte hardware-cache hit/miss. The guest Flash MMU tables above are
distinct from these host structures.

## Actual launch and clock interpretation

A retained successful C/ordinary BLE functional probe was checked through
whitelisted prepared-command and actual invocation/result metadata. The
actual child started, exited naturally with terminal 0, and records no timeout
or forced cleanup. Its executable and BIOS paths are the installed paths above.
The relevant command settings are:

```text
-M esp32,audiodev=ble_probe -smp 2
-accel tcg,thread=single -icount shift=0,align=off,sleep=off
-L C:/Work/QEMU-ESP32/share/qemu
-snapshot -nic none -display none -monitor none -no-reboot
-semihosting-config enable=on,target=native -audiodev none,id=ble_probe
```

The firmware and private serial paths are deliberately omitted. The retained
queue controller source independently uses the same clock/accelerator pattern.
This is functional/ABI evidence, not a physical latency measurement.

At S, `accel/tcg/icount-common.c:78-88,121-125,155-157` advances a shared
instruction count and converts it to virtual nanoseconds by the shift.
Shift 0 contributes one virtual ns per globally counted instruction; it does
not mean one CPU cycle or two independent per-core timelines. Idle warping
with sleep off can jump to the next timer (`:344-370`).

`target/xtensa/op_helper.c:70-81` derives ordinary CCOUNT from virtual time
and the CPU clock. Changing the CPU/Flash clock configuration alone does not
add cache stalls. Without icount, ordinary TCG virtual time is host-paced,
so host scheduling, translation and I/O overhead can affect observations.

The existing cycle mode is a separate execution contract:
`esp32.c:1015-1030` requires TCG and two cores, rejects icount/replay and
blocks migration. `op_helper.c:62-81` uses its shared tick phase for CCOUNT
and CCOMPARE. `esp32_cycles.c:208-215,1097-1118,1207-1221` owns virtual-time
advancement and timer horizons. It currently supplies no Flash stalls.
Any new stall model must stop before instruction/memory effects, process
intervening timer deadlines and permit peer-core progress. Adding costs only
after retirement, changing a CCOUNT offset, or sleeping the host is insufficient.

Task wakeup, interrupt eligibility, RTOS scheduling, binary layout, workload
and cache state are separate causal inputs. This audit supplies no dispatch
latency, maximum-event bound, physical acceptance or whole-BLE performance claim.
The neighboring 168-byte IRAM recovery remains a linked-footprint result.

## Finite source-only next step requiring main review

Proposed branch: `codex/esp32-flash-cache-timing`, worktree
`C:/Work/QEMU-ESP32/.worktree/esp32-flash-cache-timing`. Main owner coordinates
the focused branch-catalog update; this lane never edits main's checkout/index.
Recheck committed/effective ignore and clean base before creation.

Request admission for source preparation only, with no executable workloads:

1. Commit this sanitized audit and a contract/design document in the new
   worktree. Review the current main delta before choosing a base.
2. Prepare an explicitly named `flash-cache-timing=off|esp32-approx-v1`
   selection, default off. Require existing `cycle-timing=on`, two CPUs and
   single-thread TCG for v1; reject icount/replay/migration through existing
   rules and reject unsupported PSRAM configurations for this Flash-only model.
   Preserve all existing modes, including their multi-thread selection.
3. Use a shared instruction/data tag pool per core with 512 sets, two ways,
   32-byte lines. Natural physical-line indexing and LRU are explicit model
   assumptions pending hardware evidence. Resolve through the applied DPORT
   mapping, not raw virtual PC or the host soft TLB. Reset/flush invalidate
   timing state; simple disable/re-enable does not automatically mean cold.
   Invalid/disabled accesses retain the baseline fault/data path and get no
   invented successful refill. Do not change security or decryption algorithms.
4. Require an explicit bounded positive refill-service duration in nanoseconds;
   provide no invented calibrated default. Zero extra hit cost is an explicit
   approximation. Model blocking 32-byte refills and deterministic FIFO
   serialization between the cores' cache misses. This does not model explicit
   SPI transactions, PSRAM, DMA, prefetch, bus details or a full SPI arbiter.
   Report those limits. DIO/QIO/clock writes do not silently claim calibrated
   timing; v1 uses the declared service parameter.
5. Gate all extra model storage, tag lookup, counters and helpers on the named
   selection. Use pre-effect issue/address checks and resumable pending-refill
   state, integrated with the existing coordinator's timer horizon and absolute
   phase. A retry must not charge a second miss or repeat a visible access.
   Existing fast-mode generated execution must receive no new per-access work.
6. Prepare pure model tests and generated-ROM/QTest controls with explicit
   always-on failure handling, plus a compatibility plan. Source changes may
   touch only `hw/xtensa/esp32.c`, `hw/xtensa/esp32_cycles.c`, their classic
   headers, `hw/misc/esp32_dport.c` and its header, a new classic-only pure
   cache timing module/header, necessary Meson registration, focused tests/
   controller and English documentation. A translator/shared-runtime change
   requires a new exact contract review before editing it.

This requests review of a bounded model proposal, not acceptance of its
hardware fidelity or permission for an unbounded build. If the pre-effect
contract cannot be met in that scope, stop and return a revised finite plan.

## Prepared test oracle and later execution gates

Source-only preparation should define independent, finite oracles for:

- Cold then repeated hits, all 1,024 resident lines, 512 sets, third conflicting
  line and LRU, per-core isolation, split lines and MMU page boundaries.
- IROM/DROM physical aliases sharing the chosen pool, distinct physical pages,
  changed versus applied MMU mapping, per-core flush, reset and disable/re-enable.
- No charge for IRAM/DRAM/MMIO or invalid/disabled Flash; identical actual data,
  faults, status and code effects to fast mode under the supported configurations.
- A miss exits before effects; retries are idempotent; instruction/data misses
  can both occur on one instruction; faults and partial completion have explicit
  policy; no fictitious effect is introduced by a failed access.
- Two cores missing at the same modeled time: deterministic priority, two
  serialized refill intervals, hit on one core while the peer refills, and
  private hot-cache state. This tests the proposed policy, not silicon arbitration.
- CCOUNT/CCOMPARE and peripheral timer ordering across a refill, pending IRQ
  during a stall, WAITI, halt/runstall, reset and supported clock changes.
- Default-off generated helper/storage behavior, invalid property combinations,
  overflow/bad input handling, ordinary and NDEBUG model controls.

Concrete independent vectors for the proposed natural physical indexing are:

| Vector | Expected model result |
| --- | --- |
| One core: physical lines at `A=0`, `B=0x4000`, `C=0x8000`; accesses A,B,A,C,B | Same set; miss,miss,hit,miss,miss under two-way LRU: four misses, one hit. The 16 KiB stride is sets times line bytes, not total cache capacity. |
| One core: 1,024 distinct consecutive aligned lines, then the same complete walk | 1,024 cold misses followed by 1,024 hits; no third line competes in any set. |
| Core0 A, core1 A, core0 A | Two private cold misses, then core0 hit. |
| Two cold requests at time t with service L, no other request | Refill completion t+L then t+2L under declared tie ordering; peer progress/timers remain possible. |
| Fetch and DROM access resolved to the same physical line | One miss then a hit under the proposed unified physical-tag assumption. This assumption still needs explicit fidelity labeling. |

Two implementation traps already visible in source need explicit review:
`set_mmu_entry` updates the programmed table before `esp32_cache_data_sync`
applies its bytes, so a timing resolver cannot blindly use the current table
as an applied-backing identity. Also the existing generic library charges
cost at finish; simply enabling its cached flag after actual instruction
execution would not satisfy pre-effect stalls. New source must preserve
exactly-once retirement and the timer horizon for both issues.

The existing synthetic `test-esp32-timing.c` includes required calls/checks
inside C assertions. It is historical evidence and a source of test cases,
not an NDEBUG oracle. New model/controller gates must use ordinary explicit
failure handling; this proposal does not silently authorize a wider assertion
cleanup or reinterpret an optimized historical test as having run checks.

Only after source review and an immutable test/tool/input freeze should a
separate exact proposal admit finite native/model tests, one isolated offline
candidate build, ESP32/C3/S3 compatibility regressions and bounded synthetic
ROM guests. Do not overwrite installed/consumer runtimes or frozen caches.
No SDK/firmware payload is needed for the proposed model oracle.

The shared `QEMU_MAX_CONCURRENT` was read as the positive integer 4 from
PowerManga `configs/testing/qemu.json`. This audit owns zero guests. Before
any future launch, recheck that value, live guests across chats and coordinator
reservations. Admit independent functional guests up to the configured limit;
compiler processes are not guest slots. Physical/host-paced reservations take
precedence. Never terminate another owner's process.

An optional overhead comparison must be separately admitted after correctness:
a finite fixed-work IRAM control and mapped Flash hot/conflict controls, three
alternating pairs per selection, identical output checksums, separate host wall/
CPU times and guest virtual time. Those measurements would establish only
host cost for those workloads; no physical Flash accuracy follows.
