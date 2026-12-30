# Flash-cache timing: finite review and execution proposal

Prepared 2026-12-29. Source-only authorization covers this branch. **No
executable workload is admitted or run by this document.** The QEMU main
reviewer must review an exact immutable source/tool/resource capsule before
each admitted execution family. Ordinary tool approval still applies.

N1 is now completed and independently collected as the exact native-04 family;
see the [source-bound result](../validation/esp32-flash-cache-native-20261229.md).
The initially proposed command snippets below are retained planning history,
not the final executable capsule or permission to rerun it. B1, G1 and overhead
families remain unrun and require their own exact review.

## Candidate and unchanged controls

Original feature base: `d21b4bcba6453b3f12d22bf254282f800f6c749f`. Audit checkpoint:
`71774085e0`; hook correction: `41534e75a9`. The implementation commit must be
recorded with the reviewed capsule, including all selected source blob IDs.
The [model contract](../ESP32_FLASH_CACHE_TIMING.md) defines the oracles and
limits; there is no hardware-calibrated refill parameter.

After main synchronization, the inspected combined-tree source authority is
`63209bb4150efb6b6abc4a152eb25acb4f8a6923`, including the additional RGB/GDMA
corrections. The [30 December source review](../validation/esp32-flash-cache-source-sync-20261230.md)
pins that scope and preserves the original N1 authority. Any new candidate
must use a freshly reviewed snapshot of the actual current HEAD; a historical
build/capsule is not permission to compile or qualify this combined tree.

Do not run a command that imports a controller or executes metadata to prepare
the capsule without the same required review. File reads/hashes and Git
inspection are permitted preparation. Never reuse another owner's build/cache,
candidate binary, source export or mutable output directory.

Protected controls include the installed Xtensa runtime SHA-256
`046c15751633d1336e8d7599d22566bfbd09562f061d0753abbae58c0d183bd1`, its
BIOS directory, installed/consumer-pinned runtimes, retained source snapshots
and other lanes' inputs. No device/serial/Flash/SD programming or SDK build is
needed by this proposal. No push/publication/integration is included.

## Family N1: native pure model, proposed first execution

Exact primary compiler identified by file metadata, without executing it:
`C:/Work/HLV-codec/local_tools/msys2/msys64/mingw64/bin/gcc.exe`, SHA-256
`d38d4dd6bea387499487881383e644ab7c193ac8f8364dc4252d6e6cc09700e2`.
Existing GCC directory is `lib/gcc/x86_64-w64-mingw32/16.1.0`.
Assembler hash is
`24f79e3a25901e17489d5f402d60a9820ff71091f99076129edc664f03488eae`;
linker hash is
`0d083f67e07c4f0c1aa75679dba85ca4b5360e769c1f54a0927d9d3608ec9be2`.
These three hashes are **not** a complete toolchain/dependency freeze.

Source preparation retained an unexecuted capsule metadata negative: a
PowerShell array expression flattened the four proposed argument vectors.
Static JSON inspection rejected it before any owner/compiler/test execution.
Preserve that first capsule. The corrected capsule uses explicit nested arrays;
the owner independently requires all four complete argument vectors before
creating the run directory. This is a preparation failure, not a model result.

Independent owner review also withheld the third, still unexecuted capsule:
EOF flags alone did not explicitly prove that reader threads terminated, and
selected source pins did not exclude additional files in compiler include
directories. The revised owner checks `is_alive()` after joins in both success
and cleanup paths; the capsule freezes the complete source-directory namespace
as well as complete tool/DLL namespaces. Retain all withheld capsules.

Before admission, pin the complete actual compiler subprocess/dependency,
CRT/header/library and DLL namespaces, environment/PATH and process owner
implementation, independently validate output leaf safety, and choose a fresh
owned output directory under this worktree. Review actual driver arguments,
not an unbound compile-database approximation. No version/toolchain-update
command is authorized as a side effect.

The proposed commands, relative to this worktree, are exactly two serial
compilations and their two serial test executions:

```text
gcc -std=c11 -O2 -Wall -Wextra -Werror
  -I tests/unit/esp32-timing-standalone -I include
  hw/xtensa/esp32_flash_cache.c tests/unit/test-esp32-flash-cache.c
  -o .build/flash-cache-native-01/ordinary.exe

gcc -std=c11 -O2 -DNDEBUG -Wall -Wextra -Werror
  -I tests/unit/esp32-timing-standalone -I include
  hw/xtensa/esp32_flash_cache.c tests/unit/test-esp32-flash-cache.c
  -o .build/flash-cache-native-01/ndebug.exe

.build/flash-cache-native-01/ordinary.exe
.build/flash-cache-native-01/ndebug.exe
```

The actual frozen argv substitutes the absolute pinned compiler path; these
wrapped lines are a proposal, not shell text to execute blindly. The shim is
test-only and supplies standard headers; it supplies no model implementation.
Bounds: at most one active compiler/linker process family, 30 seconds per
top-level child, 120 seconds total, zero QEMU guests/SDK/device/network/audio
actors. The owner must assign the child to its private Windows Job before
execution, collect real terminal/EOF and descendant/Job closure, and retain any
failure without automatic retry. Preserve and rehash all inputs after closure.

Expected result for each test process: terminal 0, `1..9` followed by exactly
nine `ok` records, no stderr. Each case uses ordinary checks, not C assertions.
Named cases and independent expectations:

| Case | Oracle |
| --- | --- |
| Cold/warm/per-core | Core0 miss then hit, core1 independent miss, 200 synthetic ns total. |
| Capacity | 1,024 consecutive lines fill the pool; complete repeat has 1,024 hits. |
| Conflict/LRU | Addresses 0,0x4000,0,0x8000,0x4000 yield four misses/one hit. |
| Crossing/alias | Physical bytes 31..33 cause two misses, repeat causes two hits. |
| Contention/retry | Simultaneous cold requests complete at synthetic 100/200 ns; retry adds no counters/service. |
| Peer hot hit | Core1 hit completes immediately while core0 refill is reserved. |
| Invalidate pending | Cancelled core0 service remains occupied; peer/new requests complete at 200/300 ns. |
| New instruction identity | New request at old completed physical address counts a hit, not the prior retry. |
| Invalid/overflow | Invalid core/ID/boundary/time/service and counter overflow reject explicitly; initially rejected requests preserve model and output sentinel. |

The 100 ns service in these cases is synthetic test data, not a Flash claim.
An N1 pass would qualify only the pure module for those cases. It cannot pass
QOM option handling, applied-MMU translation, pre-effect stalls or virtual timers.

## Family B1: later isolated system build

Not admitted by N1. After source review and any corrections, prepare one exact
offline Windows build in a fresh owned export/output tree, with full immutable
source/configure/Ninja/dependency manifests and product hashes. Main reviewer
must choose and approve the actual existing recipe, target set, time/job bounds
and owner implementation before launch. No installed binary/cache replacement.
Shared Xtensa/header compatibility needs explicit ESP32 and S3 acceptance;
the required ESP32-C3 regression must use its source-bound reviewed binary too.
Do not assume the older installed binary contains the candidate or current main.

Bind the full combined source, including the synchronized RGB/GDMA fixes and
their current test registrations. Their main-branch reports are source-bound
context, not acceptance of this feature combination. The exact B1/G1 proposal
must include the applicable existing-model controls and meaningful ESP32/C3/S3
regressions, with actual executed case counts and target-availability handling.

## Family G1: later synthetic integration oracle

Prepare and review a finite controller/source capsule separately after B1.
Use locally encoded LX6 ROMs and a disposable synthetic read-only Flash seed,
no SDK or private firmware. Build the program's complete expected memory,
register, exception and model-counter results independently before execution.
Each guest has a reviewed natural QMP exit, bounded sockets/deadlines and
input/product/closure collection. An early setup failure is not a model result.

Proposed bound: twelve named scenarios, one fresh guest in baseline
`cycle-timing=on,flash-cache-timing=off` and one in `esp32-approx-v1` per
scenario: **24 functional guests** total. At most 10 seconds of resumed host
execution per guest, 30 seconds whole guest lifecycle, and 900 seconds family
bound. Add exactly six launch-option negatives (unknown selection, missing
duration, unused duration, icount, multi-thread, PSRAM), each with terminal
nonzero and no guest progress. Record exact argv and expected diagnostic.
This count does not admit additional retries or performance samples.

| Scenario | Required oracle |
| --- | --- |
| 1. Mapped instruction hot/cold, TB reuse and QOM ownership | Real code results identical; cold fill only once, repeated TB execution still contributes hits. In the same paused model guest, call `qom-list-properties` for `esp32-machine` (which creates/releases a temporary instance), confirm counters survive, then resume more mapped work and confirm counters still advance. Destroying a non-owner must not disable the active model. |
| 2. DROM ordinary/literal/FPU reads | Exact payload/register values plus independent physical-line hit/miss totals. |
| 3. IROM/DROM aliases | Same physical line shares the declared per-core pool; virtual addresses alone do not choose tags. |
| 4. Crossing page/line | Instruction crossing 32 bytes and noncontiguous 64 KiB pages produces the computed fills without wrong bytes. |
| 5. Geometry/conflict | Controlled same-set third line versus separate sets has the independent two-way LRU outcome. |
| 6. Per-core/refill contention | Private hot state; cold same-time accesses serialize by declared tie ordering while peer IRAM advances. |
| 7. Programmed/applied MMU | Writing an entry alone does not retag old backing; actual synchronization changes the snapshot and conservatively flushes. |
| 8. Reset/flush/disable | Per-core reset/flush cold state, unchanged peer state; disable/re-enable without refresh retains hot tags. |
| 9. Baseline faults and overlays | Same invalid/disabled read values/status/IRQ and internal ROM/IRAM/RTC bytes; no successful refill charge. |
| 10. Pre-effect/IRQ | Sentinel load/register effects remain absent before due service; timer becomes pending; peer progresses; exactly-once completion afterward. |
| 11. Clock changes during refill | Peer changes CPU Hz; absolute service deadline and CCOUNT/CCOMPARE phase retain their defined edge ordering. |
| 12. WAITI/runstall/stop-resume | Bounded wakeup and reset behavior, no host-time advancement during stop, no deadlock or duplicate reservation. |

The actual controller may reveal that a scenario needs more than one guest or
an unavailable observation. Revise and review the finite capsule before launch;
do not silently increase this bound or replace a missing oracle with a pass.

Before integration, separately run the main owner's established meaningful
ESP32/C3/S3 compatibility controllers with the exact reviewed candidate/default
settings and owner/resource bounds. Their actual per-controller guest counts
must be enumerated from the frozen controllers; the phrase 'run compatibility'
is not blanket execution permission.

Read the shared positive integer QEMU_MAX_CONCURRENT again at admission and
count actual live guests across chats. Previously observed value was 4.
Coordinate actual starts/natural closure with the owner. Independent functional
guests may overlap up to the configured limit; compiler processes use no guest
slots. Physical/host-paced reservations take precedence. Never kill another
owner's actor. This source lane currently owns zero actors.

## Optional later overhead family

Not admitted by N1/B1/G1. If requested after correctness, propose three
alternating baseline/model pairs each for fixed IRAM work, mapped hot Flash and
mapped conflicting Flash: eighteen additional guests, identical result checks,
separate host wall/CPU measurements and modeled virtual time. Fix host workload
and clock settings and report finite ranges, not a generalized performance or
hardware-accuracy claim. Reuse no physical reservation without coordination.
