# Full-game heap observation source

The collected Compact16 full-game measurement still stops at the genuine
failed shot-pool allocation. The firmware owner assigned this separate
QEMU-only observation seam to this lane; production/physical logging stays
firmware-owned. No additional memory optimization is selected by this source
preparation.

[prepare_heap.py](../tests/guest/ble-game/prepare_heap.py) exports a fresh,
separately named Compact16 external-HCI project from the same immutable
firmware source. The selected recipe, resources, security, 400-slot capacity,
Float32 fields and genuine malloc/free semantics remain unchanged. The
original 92 generated engine files are retained. Only the selected `tools.c`
compile operand is replaced by a separately generated build-local copy;
[prepare_heap_tools.py](../tests/guest/ble-game/prepare_heap_tools.py) binds its
exact preimage and proves reversal of the include and failure-site call.

After genuine nonzero `malloc` returns NULL, the normal application task
calls the previously reviewed helper with the actual request and the pinned
no-PSRAM malloc capability mask `MALLOC_CAP_DEFAULT | MALLOC_CAP_INTERNAL`
(6144). The public SDK `heap_caps_get_info` takes its normal per-heap locks.
The helper records matching-capability total free bytes and the largest free
block. This is an after-return, racing, non-atomic observation: it cannot
establish allocator-internal availability at the failed instant.

Capture has no dynamic allocation, registration, global storage or logging.
Only after capture returns does the existing application console receive
the numeric receipt. That output path may take its normal console locks;
it is never invoked from an allocator callback, ISR or held allocator lock.
No pointer, allocation contents, panic body, register, stack or key material
is persisted. The SDK/tool inputs and installed QEMU are unchanged.

The explicit `--diagnostic-heap` controller mode is mutually exclusive with
functional gameplay and the prior stop-only observation. It requires a
complete numeric receipt plus the actual error/stop evidence after the first
HIDS Enter epoch. Numeric receipt alone and old stop-only evidence fail the
predicate. Diagnostic completion always retains functional/game acceptance
false; actual process terminal, owned quit, EOF, reader join and input guards
are still independently required by its future case.

Thirteen pure source/privacy controls pass, including exact reversal,
changed-preimage rejection, numeric validation and omission of canary/error
body data. The following separately reviewed SDK and observation cases are
now collected; the original source-only checkpoint remains retained.

## Collected target and observation

The fresh SDK build passed all 1,010 actual source operands, the unchanged
92-file original generation, Compact16 ABI and partition checks. All 51,415
inputs and the complete 31,837-file SDK inventory remained unchanged; eight
products were rehashed. Actual slot64/index2/pointer4/all five Float32 fields
remain bound to the selected header, with active alignment-four compiler
guards and successful fresh consumer compilation. Allocated static DRAM and
IRAM addresses and sizes match the prior Compact16 image. Only the Flash
application grew 224 bytes. SDK and owner terminals are zero, with natural
Job closure and no timeout.

The one normal-ROM/raw-MTD observation completed after genuine secure host
admission, game handoff and one HIDS Enter notification:

| Numeric field | Actual bytes/value |
| --- | ---: |
| Requested allocation | 25,600 |
| Capability mask | 6,144 |
| Matching-capability free bytes after return | 20,344 |
| Largest matching block after return | 19,456 |

The subsequent source identities are `tools.c:149 memory_allocation` and
`shots.c:92 shots_once_init`, followed by the engine stop marker. The
after-return total is 5,256 bytes below the request and the largest block is
6,144 bytes below it, excluding allocator overhead. These differences do not
establish an atomic allocator-internal state or prove a fragmentation cause.
They do show why a proposed 768-byte or 1,280-byte saving cannot simply be
assumed to solve this observed budget by itself.

Diagnostic collection passed; functional/game acceptance remains false.
The inner expected terminal is one; the owned QMP quit succeeded and actual
QEMU terminal zero, pipe EOF and reader join were observed without force.
The owner closed naturally with terminal zero and no remaining Job process.
All 66,569 inputs and the complete SDK inventory stayed unchanged. The model
recorded one notification and no fault; installed/consumer QEMU is unchanged.
The [sanitized result](validation/ble-game-heap-observation-result-20261228.json)
keeps these scopes separate. No repeated observation is needed.

QEMU main also independently accepted the separate six-arm Full production
comparison at result checkpoint `efdc5ee367bb4fb4a136c3ad0c8b7b3c0c498afa`,
using source `400a2b6c353fc6abc87e3101a3f4358ec044a68e`. Its strict state,
RNG, resources, raster, palette and complete PCM comparisons do not establish
target heap availability. Any new combined memory repair needs its exact
immutable firmware handoff, preserved recipe and appropriate renewed
behavior/target/guest evidence. Later initialization calls follow shot init;
passing this one allocation alone is not a complete gameplay memory budget.
