# B1 combined-tree Windows build capsule

Completed build-only qualification: see the independently collected
[30 December result](../validation/esp32-flash-cache-build-20261230.md).
Its exact source is `0d02cd80f667f062a6ebc245d654744fac3cec94`; later validation
helper commits do not change that producer identity. This result does not
admit any test, guest or benchmark.

Prepared 30 December 2026 under the human's request to build current Flash-cache
HEAD with RGB/GDMA and subsequently qualify ESP32/C3/S3. This document grants
no execution. The exact immutable capsule requires the main reviewer's decision.

The production base is `ff973c5eb7bb83c387b27486a94a3861e2ebee57`, containing
combined implementation `63209bb415` and RGB/GDMA commits `b8d2182459` /
`04ddd3dd2e`. Host-owner support is committed separately before selecting the
actual capsule source SHA. Full source/tree and owner identities must be recorded
in the manifest; a moving worktree is not a compiler input.

## Source and dependency preparation

Use an owned, initially absent `.build/fc-b1-01/` directory. Export selected
build namespaces from raw Git with per-command LF settings and verify every
regular file against its raw Git blob. Include all production code, configured
tests, build scripts/metadata and required documentation-build metadata. Exclude
diagnostic evidence (`tests/results`, `docs/validation`), consumer guest/SDK
fixtures and research outputs; do not copy private firmware or UART material.
Record every excluded namespace and selected path in the export proof.

Record all Git symlink/gitlink declarations. Materialize the four existing
Windows regular-file aliases for `atomic.h` / `compiler.h` and record the three
unused Linux directory aliases as omitted. No link may redirect outside the
owned source. Copy only the declared existing local DTC/keycodemapdb/Slirp
sources, without VCS internals or another lane's build/cache. Pin original and
owned bytes; declare the three wrap-hash metadata LF conversions. Predeclare
any empty Meson lock metadata before freezing complete input membership.

Freeze complete source and owner namespaces, MinGW and actual MSYS command/
runtime/header/data namespaces, System32 DLL membership, command script, source
archive/proof and installed-runtime controls. The capsule is private and ignored;
publish only a sanitized source-bound result after collection.

B1-01 is retained unexecuted after a source-review startup hold. Its ordinary
`-B` owner route allowed site/.pth processing before the input guards. The
focused successor uses a pinned `pwsh -NoProfile -NonInteractive -File` launch
script and `python -I -S -B`. The launcher verifies a hash-bound independent
receipt with `executionAdmitted=true` and matching `manifestSha256`, rejects
nonempty Python/compiler/Bash overrides, and establishes the declared native
owner environment before Python. `MSYSTEM` is absent in that environment; it
is present only in the separately declared Bash build-child environment.

Always-on owner startup guards require isolated/no-site/no-user-site,
bytecode-disabled, ordinary Python and actual `sys._use_alt_sep=false` before
project imports. The owner verifies the exact helper bytes and complete owner
membership before importing the existing process support. Native path spelling
is part of the System32 membership contract, not a reason to normalize or
replace its frozen authority. The NoProfile parent and its runtime namespace
are pinned too. A successor changes no production cache/model source.

## Exact build contract

The declarative product list is:

```text
qemu-system-xtensa.exe
qemu-system-riscv32.exe
tests/qtest/esp/esp-qtest.exe
tests/unit/test-esp32-flash-cache.exe
tests/unit/test-esp32-timing.exe
tests/unit/test-esp-rgb.exe
tests/unit/test-esp-gdma.exe
```

Use the established offline two-system MinGW configure route, with internal
FDT, gcrypt, pixman, SDL, Slirp, stack protector, static preference, `-Werror`,
downloads/docs/tools/plugins/GTK disabled and ESP debug logging disabled.
Record the full actual argument vector and package version in the worker.
Configure an initially absent out-of-tree build directory, then execute exactly
one `ninja -j2` graph for the seven products. Do not install, run a test, query
an executable's metadata, start a guest or perform a benchmark in B1.

`tools/run_esp32_flash_cache_build.py` reuses the independently collected N1
assigned-before-ResumeThread Job and explicit-pipe/reader closure mechanism.
Only optional per-family deadline/output bounds are added to that mechanism;
N1's existing default limits and frozen capsule are unchanged. One inherited
Job contains the complete configure/Ninja family with no breakaway permission.
Bounds: 2 Ninja jobs, 16 simultaneously active Job members, 3,600 seconds for
the single worker, 4,200 seconds for owner/preflight/collection, and 8 MiB per
captured stream. Require actual terminal zero, two EOFs, ended reader threads,
no descendants/final Job members, unchanged complete inputs and seven nonempty
hash-bound products. Preserve any failure without an automatic retry.

Fresh owner-side resource gates are at least 4 GiB available physical RAM,
6 GiB free on the output volume and host CPU below 85 percent at its sample.
The reviewer/coordinator must also check actual competing work and reservations
before admission/start. These are operational bounds, not a performance claim.
B1 consumes zero of the shared guest slots; compiler processes are not guests.

Full QEMU is assertion-enabled. The standalone N1 NDEBUG result is not a
configuration instruction for the system build. Required owner behavior and
collection gates remain ordinary always-on code.

## Separate post-build gates

Independently collect exact products, generated configuration and compile graph
before a product-bound regression capsule is admitted. That capsule must include
meaningful ESP32/C3/S3 controls and applicable RGB/GDMA behavior, actual executed
case counts, transport/owner closure and complete original inputs. Preserve the
known long-prefix relocation/startup and empty-filter observations from the main
RGB/GDMA reports. Use explicit owned ROM paths and fresh output/capture roots;
never repair a test by replacing installed consumers or weakening its oracle.

Flash G1, temporary-QOM-owner lifecycle proof, physical timing and host overhead
remain separate scopes. A successful B1 only proves the recorded build graph;
it cannot accept those runtime or accuracy properties.
