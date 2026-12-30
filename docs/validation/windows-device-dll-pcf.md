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
