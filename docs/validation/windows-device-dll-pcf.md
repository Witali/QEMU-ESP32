# Windows PCF DLL validation

## First real-host build: PCF04

Source snapshot: `b5f6db403f247bb96f699bb9db9f3f7bd512cdab`.
The source archive was compared byte-for-byte with every raw Git blob before
execution. The finite offline family used two Ninja jobs, the existing qualified
Windows Job owner, complete frozen input membership/hashes and fixed controls.
No installed runtime was changed.

Observed results on 2026-12-30:

| Stage | Result | Wall time |
| --- | --- | --- |
| Offline configure | Natural exit 0 | 37.27 s |
| Initial Xtensa host/module and QTest build | Natural exit 1 at EXE link | 835.40 s |
| PCF behavior/startup controls | Not reached | — |
| Controlled implementation edit / DLL-only rebuild | Not reached | — |

Ninja reached step 1444 of 1510. Its EXE response file selected both
`libglib-2.0.a` and `libglib-2.0.dll.a`, producing duplicate GLib definitions. It
also selected `libslirp.a` while the Slirp header declared DLL imports, producing
unresolved `__imp_slirp_*` references. The selected package metadata was
Slirp 4.9.3 and GLib 2.88.2.

The source cause is the existing `dependency('slirp', static: true)` selection
despite the new module mode requiring shared GLib. Slirp's package metadata
requires GLib and supplies `LIBSLIRP_STATIC` only in private compiler flags.
The focused correction selects shared Slirp only in `windows_device_modules`
mode. The existing default, Linux and static-build choices retain their earlier
selection. This correction requires a fresh actual build; it is not yet runtime
acceptance.

Both direct children, their descendants and output readers closed naturally.
All four capture streams reached EOF, no forced cleanup occurred, the final Job
active count was zero, and complete before/after input checks passed. The source
remained in its initial state; the controlled PCF edit was never applied.
The original failed archive, plan, outputs and report remain local and unchanged.
No retry was performed in this family.

No real PCF DLL startup, I2C result, zero-core-compilation result or no-EXE-relink
proof is credited. The 835.40 seconds combine compilation and the failed link;
they are not a successful initial-build measurement or a speed comparison.
Earlier ABI feasibility evidence remains scoped to its
[separate probe receipt](windows-device-dll-probe.md).

## PCF05 input-check negative

The corrected source snapshot `016850a9078ea3e8bbd41cc5b47d3e95f342ff80`
was independently reviewed. Its owner stopped before creating build outputs or
launching any child because the complete System32 path set did not compare
equal. No compiler, configure or QEMU command ran in this attempt.

The launch incorrectly gave the native Python owner the MSYS child environment.
For the pinned MinGW Python 3.14.6, setting `MSYSTEM=MINGW64` selects
`sys._use_alt_sep=1`: `Path` strings use `/`, whereas the frozen native inventory
uses backslashes. Matching-scope file-only controls varied only `MSYSTEM` and
reproduced this spelling difference. Both controls compared the complete
normalized membership and hashed all 3757 originally pinned DLLs: no files were
added, removed or changed. This establishes no OS DLL authority change.

Preserve the stopped owner/plan and its launch receipt. A fresh successor keeps
the complete original authority, uses the native owner environment with
`MSYSTEM` absent, and retains the explicit MSYS environment only for its child
commands. An always-on startup guard must reject the wrong owner context before
input collection. No input comparison is normalized or exempted in that owner.

The planned one-description edit tests independent rebuilding with the same
undefined-symbol set. The current module archive still feeds `qemu.syms`; adding
a different host import can change that file and trigger an avoidable EXE link.
Therefore this first edit cannot establish general independence for every
ABI-compatible implementation change. The fixed-host import-surface/build
dependency boundary needs a separate focused correction after the first real
PCF result.

## Real PCF DLL baseline: PCF07

Source snapshot: `68ca067b1ee28c1a27d03e7333b1f25b24d5301d`. The corrected
target-specific library gate passed. The real Xtensa executable, paired import
library/bootstrap header, PCF DLL and QTest runner built successfully.

| Stage | Actual result | Wall time |
| --- | --- | --- |
| Configure and selected-edge dependency gate | Exit 0 / gate passed | 47.16 s |
| Initial host/PCF DLL/QTest build | Exit 0 | 838.93 s |
| Existing PCF8574 oracle | Exit 0, 13 report cases passed | 34.79 s |
| Existing PCF8575 oracle | Exit 0, 18 report cases passed | 33.31 s |
| Additional startup/instance controls | Stopped at a test-vector error | 0.86 s |
| Implementation edit / DLL-only rebuild | Not reached | — |

The DLL was used by both original device suites. PCF8574 covered all 256 input
masks, all 256 output byte values, GPIO transitions, overlapping input sources
and an external sink on released P0. PCF8575 covered byte pairs, partial access,
input/panel behavior and all 16 output pins. Existing panel/UART selections and
their documented invalid machine-address cases were included by those suites.

The additional helper incorrectly used `-device pcf8574,help` to test missing
provider instantiation and expected an error exit. QEMU's help path deliberately
exits successfully after its missing-device diagnostic. The corrected vector
requests a real instance without a provider; it also records each actual CLI
terminal before checking the expected status. No loader/model failure is
established by the old help-vector mismatch.

Full before/after input checks passed. All five direct children and output
readers closed naturally, ten output streams reached EOF, no owner forced
cleanup occurred, and the final Job active count was zero. The source stayed in its initial state; no
controlled implementation edit or incremental build was attempted. Retain the
original report and all per-control outputs unchanged.

The case counts above are the actual populations in the two model reports;
they are distinct from narrower configuration counts printed by a suite. The
original oracles use their declared paused-QTest process termination. Successful
direct helper exits and owner closure do not establish that every inner QEMU
process used a natural QMP quit.

This is real device/baseline evidence, not no-EXE-relink acceptance. The four
instance control sequence and module-only rebuild proof remain pending. The
later human requirements for chip address straps/ranges and same-bus collision
errors postdate this source snapshot and are not credited by these results.

## Retained-pair implementation rebuild: PCF08 and PCF09

The continuation retained the exact PCF07 EXE, import library and DLL pairing.
Its source was the original snapshot plus the committed startup-control fix.
Complete source/build copies were compared by content and modification time.
Only the new copy's symbol-generator working directory and its single manifest
reference were projected; every other serialized field and build edge retained
an exact inverse. The original cases remained immutable.

PCF08 passed the corrected startup controls: disabled loading, missing/relative
libraries, duplicate module selection, unknown settings, missing provider and
unknown device property. Four real instances at 0x20, 0x3f, 0x21 and 0x27 shared
I2C0 with isolated latches, partial PCF8575 transactions, five supported PCF8574
nINT edges, system reset and natural QMP quit/reader EOF.

The controlled implementation edit added a PCF8575 class description, keeping
the ABI, protocol and imports unchanged. The DLL target completed in 2.50 s.
The original collector then failed because it searched raw strings for ` -c `
and ` -shared`, while the actual producer quoted those argument tokens. Retain
PCF08's failed verdict. Both actual direct children exited zero, full before/
after input checks passed, all four capture streams reached EOF, readers closed
and the final Job active count was zero.

A separate read-only reader decoded all five actual Windows command vectors
and joined them to the appended Ninja records and complete file mutations:

| Actual work | Result |
| --- | --- |
| Version-header generator | Content and modification time unchanged |
| PCF8575 implementation compilation | One module object, from the new controlled source |
| PCF archive and undefined-symbol generator | `qemu.syms` content and modification time unchanged; real restat path exercised |
| DLL link | DLL changed; actual import set retained 9 host functions and 4 host DATA symbols |
| Core compilation / EXE link | Zero commands; EXE bytes and modification time unchanged |

The six changed build files were the PCF8575 object, module archive, DLL,
DLL import library and two Ninja bookkeeping files. The reader used the actual
direct command route; no response-file execution was inferred. Capture lengths
and EOF were recorded at native closure; current log hashes were bound during
read-only collection.

PCF09 ran only the missing fresh-process check against those immutable products.
It passed the new DLL-description marker and repeated the four-instance input/
output, partial-pair, latch isolation, nINT and reset checks. There was no
compilation or linking replay. Complete original-case/tool inputs and original
file modification times passed before and after. Its direct child exited zero,
both capture streams reached EOF, readers closed naturally and the final Job
active count was zero. Its 94.98 s total includes full input/closure collection.

Together these results establish the retained Xtensa pair's same-import-set
DLL-only implementation rebuild and use of the changed DLL on fresh startup.
The 2.50 s Ninja duration includes compilation, metadata/archive work and linking;
the earlier full initial build performs different work. Matched built-in build
turnaround and runtime CPU/throughput comparisons remain unmeasured.

The module archive still feeds the host symbol dependency. A new host import
can therefore trigger an avoidable EXE link; the fixed-host boundary remains
pending. This retained-source proof also predates the additional merged RGB/
GDMA fixes. Current-tree/default-off/C3/S3 compatibility, address straps/ranges/
collisions, runtime pin modes and SSD1306 remain separate acceptance work.
Built-in source and default selection are preserved.
