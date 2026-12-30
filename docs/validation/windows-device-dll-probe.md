# Windows device DLL feasibility probe

Collected 2026-12-30 from the Windows device DLL worktree. This establishes
MinGW import/constructor feasibility only. It is not real PCF acceptance,
full-QEMU compatibility, or evidence that an EXE relink was avoided.

The probe uses the production bootstrap metadata layout and PE import generator.
The small host exports a function and data. The DLL reads/writes that host data
both directly and through a statically initialized pointer, and its native
constructor queues an initializer that the host validates before calling.

| Collected item | Result |
| --- | --- |
| File-only PE reader tests | 8 passed: 32/64-bit function/BSS data, truncation, bad ordinal/extent, forwarder, unknown section, overlap and machine consistency |
| Native source/tool inputs | Complete frozen 3-file source namespace, existing 33,606-file MinGW/Python/header/CRT namespace and 3,757 System32 DLL members; before/after membership and hashes passed |
| Build/test commands | 24 serial commands: 2 hosts, 8 DLLs, 2 import-library generations and 12 native controls |
| Modes | Ordinary `-O0`; optimized `-O2 -DNDEBUG` |
| Controls in each mode | Valid function/DATA imports; wrong metadata version; wrong queued initializer kind; missing query; wrong host digest; disabled missing file |
| Native entry and rejection | Queued exactly once; invalid cases left host data unchanged, cleared the queue and unloaded before returning; disabled cases entered no DLL |
| Closure | All 24 direct children returned zero; all captured streams reached EOF, reader threads joined and descendants closed naturally; no forced cleanup; final Job active count zero |
| Collection duration | 54.97 s total including full input checks and final collection; no performance claim |

Provenance hashes:

- Frozen probe02 plan: `7fa554c6fb8f2e982ea854d474718c9d4c1f1f2fff40fab16ee7ff679faea135`.
- Independent source review: `f5fc8b689734209aefd878ecfa6743f11bfe208ae1b28bf97cefdb0643427842`.
- Executed owner: `fe713daa0d3e058f6eb7976f84f55039bd08a3fc4dc1c276afd43cbabea44eb2`.
- Reused qualified Job/pipes/input collector: `1d47374786f6cff538b79a9abfc1bb08d3cdc40bfc166078a61c741ef43975f0`.
- Actual result: `2ea1aed16363a09aa3645848c31c41f9fd298a6e3b7df47781c13d89b9c61324`.

Preserved negatives: the first unexecuted packet was held during source review
for process ownership, input binding and environment corrections. Probe02 had
two resource refusals before its owner started; both remain separate from the
eventual consumed family. A preparation-time Meson source-introspection command
unexpectedly attempted compiler detection and failed to locate cc1; its initial
failure and diagnostic prefix remain local. No negative was overwritten or
counted as a successful native case. Probe01 remained never run.

Raw command/output, process metadata, inventories and generated binaries remain
ignored and local. Installed runtimes and the primary checkout were unchanged.
