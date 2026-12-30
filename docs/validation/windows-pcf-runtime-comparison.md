# Matched PCF runtime comparison

Status: benchmark source prepared; no runtime percentages have been measured.
This is separate from the pending PCF DLL-only rebuild proof. The successful
PCF07 device suites establish functional baseline evidence, not performance.

Use [the comparison helper](../../tools/benchmark_windows_pcf_dll.py) inside the
existing qualified Windows Job owner and a finite reviewed execution capsule.
The helper reuses the bounded QTest/Panel and I2C Master fixtures. It introduces
no production instrumentation, controller adapter, device thread or polling.

## Match the two arms

Use identical PCF8574/PCF8575 C bodies, target, core configuration, optimization,
toolchain, headers, ROMs and shared dependency binaries. In particular, preserve
shared GLib/Slirp linkage in both arms. Comparing an old installed executable or
the ordinary default-off static-Slirp selection would confound the DLL cost.

The built-in control should use an exact benchmark-only registration/link
projection, keeping the same opt-in host configuration otherwise. Prefer
compiling the two unchanged PCF sources with the same flags except `BUILD_DSO`
and linking those built-in registration objects with the retained core objects.
Bind the full ordered linker inputs/flags from the actual producer, permit only
the declared placement and output-path changes, and prove the retained object,
header and dependency identities. This route still requires an actual control
build and functional qualification; it is not yet collected evidence.

If that narrow projection cannot preserve the build contract, use the original
`system_ss` source selection in an isolated matched build. The DLL arm uses its
normal provider target and paired host import library/bootstrap. Do not modify
the installed runtime, silently rewrite the preserved PCF07 build or introduce
a new product option. The user explicitly requested keeping the built-in
implementation until the external provider is fully functional.

Run the same correctness oracles in both arms before admitting timing results.
Freeze the two complete build identities and the helper/tool/runtime inputs.
Preparation and compilation need no quiet reservation. Coordinate a short quiet
window only for the frozen measurement sequence, after its actual artifacts and
fixed workload are ready. Record unexpected concurrent load as a limitation;
do not hide samples or automatically launch more measurement sweeps.

## Fixed measurements

The helper defaults to four alternating built-in/DLL pairs for each chip, plus
one discarded pair per chip to prime process/file caches: twenty fresh QEMU
processes, one at a time. Each process has the existing 60-second fixture limit.
The outer owner must impose the family deadline, descendant/HOLD/output bounds
and actual natural closure. The frozen packet may select another explicit
supported pair/iteration count; the helper performs no adaptive retries.

Each process uses the same ESP32 modular machine, one PCF at address 0x20, a
stopped guest CPU and the QTest accelerator. It collects these separate results:

| Measurement | Work and checks | Interpretation |
| --- | --- | --- |
| Startup | Process launch through the same first MMIO response | Warm-cache process/machine/provider startup, including DLL load/validation in that arm |
| Output | 64 I2C writes of 30 deterministic bytes, ordinary controller/ACK/completion checks, final latch readback | Controller/device output path; GPIOs have no downstream frontend consumers |
| Input | 64 external GPIO input masks followed by checked 30-byte I2C reads | GPIO input and controller/device read path |

Each throughput batch excludes eight fixed warmup iterations. The PCF8575
payload uses complete low/high byte pairs; PCF8574 uses its original single-byte
latch. Always-on checks verify the actual I2C phase counts and returned bytes.
Both arms use the same operation counts, values, addresses and process protocol.

Record monotonic wall time and Windows `GetProcessTimes` user/kernel CPU deltas
for the selected QEMU process around each batch. Python driver CPU is excluded
from those process CPU counters; transport parsing, MMIO, controller work and
QEMU response IO remain included. The FILETIME representation uses 100 ns units;
this is not a claim of 100 ns measurement accuracy or effective resolution.

Raw samples retain actual arm order, cache-warmup status, payload/phase counts,
CPU counters, wall time, throughput and natural closure. Report paired DLL minus
built-in differences, ratios, medians and the full difference range. A negative
percentage is possible; do not assume the DLL is slower. A zero CPU baseline
produces an unresolved ratio, not a fabricated percentage. Judge small effects
against the observed pair variation and measurement limits.

These results describe this QTest-driven I2C/GPIO workload. They cannot isolate
the cost of one imported function call, establish real guest/application speed,
or predict display/H4/other provider overhead. Report an unresolved small effect
when transport, process accounting granularity or noise prevents a useful bound.

## Current evidence

The matched built-in control has not yet been collected. No benchmark guest or
compiler family was launched while preparing this helper. Source-only checks
must be distinguished from actual operation, CPU collection and timing evidence.
