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
