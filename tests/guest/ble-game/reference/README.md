# Failed-allocation observation reference

At its original checkpoint this reference was deliberately unwired and
uncompiled. The separately named heap-observation exporter now copies it
into its isolated diagnostic project after source review; see the
[collected observation](../../../../docs/BT_BLE_GAME_HEAP_OBSERVATION_20261228.md).
That does not alter any earlier exporter, source list or frozen case.
The firmware owner retains the production/physical logging and repair seam.
No SDK or allocator callback is changed by this helper.

The intended call site is the ordinary application task, immediately after
the genuine nonzero `malloc` request returned `NULL` and before the existing
error logger. Preserve that result and all existing error handling. Do not
call this helper from an allocation hook, an ISR, a heap walker callback or
while holding an allocator lock. `heap_caps_get_info` itself takes normal
per-heap locks; this is not a lock-free helper or an allocator-internal probe.

The helper writes only caller-owned numeric fields. It does not print,
register callbacks, allocate, retain pointers or modify any allocator state.
The owner must separately review a bounded numeric output path after capture;
the existing console path calls the UART driver and is not a suitable generic
heap-failure callback. Never emit pointer values, heap contents, arbitrary log
bodies, device identities, security material or input values.

Pass the capability mask of the actual failed allocator path. In the pinned
SDK03 no-PSRAM recipe, ordinary `malloc` reaches
`heap_caps_malloc_default`, whose external-allocation-disabled branch uses
`MALLOC_CAP_DEFAULT | MALLOC_CAP_INTERNAL` (6144). The application sources
contain no `heap_caps_malloc_extmem_enable` call. A changed recipe or explicit
capability allocator must be rebound instead of assuming this mask.

The [source/API binding](../../../../docs/validation/ble-game-heap-probe-source-20261228.json)
pins the inspected implementation and effective configuration. The local
SDK heap manual explains why total free memory does not establish that one
contiguous allocation can succeed. Both fields are observations **after**
the failure: other tasks can allocate or free in between, and the SDK walks
matching heaps separately. Do not describe them as an atomic snapshot at the
instant of failure or infer fragmentation from total free memory alone.

The reference does not measure the physical failure, fix the shot allocation
or qualify the full-game guest. The original 400-slot capacity, full sound,
security policy, two-core/no-PSRAM recipe and installed QEMU remain unchanged.
Compilation or runtime use requires the corrected immutable firmware handoff,
explicit physical-window clearance and a fresh exact case review.
