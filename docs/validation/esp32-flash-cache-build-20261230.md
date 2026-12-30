# Combined Flash-cache/RGB/GDMA build, 30 December 2026

## Accepted scope

An isolated Windows build of production source
`0d02cd80f667f062a6ebc245d654744fac3cec94` completed and passed independent
file-only collection. This source includes the RGB/GDMA merge `63209bb415`
and the native-owner startup correction. The later R1 controller preparation
is separate source authority and was not compiled into these executables.

This qualifies the exact offline build. It does not qualify native test
execution, ESP32/C3/S3 compatibility, enabled-cache integration, temporary-QOM
ownership, physical latency or host overhead. Those require their own finite
product-bound review and collection.

The private capsule is `.build/fc-b1-02/` in the Flash-cache worktree. Its
manifest SHA-256 is
`eb25898e06daf5838c6fd3530b2e8250d67a2969a07b29da7587bf0f0a22ec4b`.
The raw-Git/LF export verifies 10,519 blob identities; 11,002 materialized
source files include four declared regular-header aliases, three omitted
unused Linux directory aliases and 485 existing local offline dependency
files. Three wrap-hash metadata LF conversions are explicit in the proof.
Diagnostic/private firmware/UART namespaces are excluded from the export.

## Execution and closure

One admitted Bash family performed offline configure and one `ninja -j2`
graph for seven products. The final Ninja status is `1892/1892`; its output
log contains 2,278 records because some actions produce multiple outputs.
The generated compilation database contains 2,404 declared compilation
records; this is not a claim that all database records were executed.

The full build has assertions enabled (`b_ndebug=false`), optimization level 2,
warnings as errors and `wrap_mode=nodownload`. No compilation-database command
defines `NDEBUG` or `G_DISABLE_ASSERT`. The cycle, RGB/GDMA and unit source
bindings were independently joined to their actual generated compile edges.
The standalone N1 NDEBUG result remains a separate pure-model qualification.

The worker exited naturally with terminal zero. Both captured pipes reached
actual EOF, their reader threads ended, and the final Windows Job had zero
active members and 6,866 total process creations. There was no timeout or
forced cleanup. Before/after complete namespace and hash checks passed for
all 67,845 declared inputs, including installed-runtime controls. The owner
took 1,138.508 seconds; this is an operational build duration, not a cache
performance measurement. No installed runtime was activated or replaced.

The owner report records stdout/stderr lengths of 182,938/218 bytes and their
closure states. Its report SHA-256 is
`7d731903aa0b82a5583d209432bad982afc34dcf4128eedd6245c440cfa478d6`.
Transcript hashes were independently collected afterward; the report did not
record hashes at the historical closure instant. The independent collection
receipt is `esp32-flash-cache-b1-02-independent-collection-20261230.json` in
the established project-local review directory, SHA-256
`f72e3c332c86e1f8cf15673f63da29b68db22c2e2d30d90ec811cfa11e7d1dc7`.

## Collected products

| Product | Bytes | SHA-256 |
| --- | ---: | --- |
| `qemu-system-xtensa.exe` | 74,823,806 | `c280162934676ed159a9ba96943f944482641ec728e9d39ff8eb77d9f80dc08d` |
| `qemu-system-riscv32.exe` | 79,053,992 | `7b0c8471f554588220ddc3fd7206ffaa2caee0f093498b3c7d28f1042f3a1970` |
| `tests/qtest/esp/esp-qtest.exe` | 8,077,954 | `1b7bab157e589bddbd76e2c1dc693013de300f5c228fbb2a29ffe53073a962e3` |
| `tests/unit/test-esp32-flash-cache.exe` | 6,824,111 | `8e3f1a052d2bb10ebeb52fd979976bb2422288ba598fdc7ff06e1b987f2abdc9` |
| `tests/unit/test-esp32-timing.exe` | 6,905,041 | `15d202303936bf1a1edb63572ccef59f6551af581dcc064e7945eabfb85ee997` |
| `tests/unit/test-esp-rgb.exe` | 7,237,028 | `8c95545ba54721b1dd95c245a9482e7b3fd18da7b9f379a485f89994df56abaa` |
| `tests/unit/test-esp-gdma.exe` | 6,630,057 | `643148b87826354eb5d6281e57d7aa1773db82ba87fac38057626af29ffa52ed` |

## Preserved preparation/resource negatives

B1-01 remains unexecuted after source review found that its ordinary `-B`
startup allowed site initialization before guards. B1-02 uses a pinned
NoProfile parent, `-I -S -B`, native path/environment guards before project
imports, and a separate explicit MSYS environment for the build child.

An external PowerShell preflight first rejected a misspelled Boolean literal
before starting the candidate owner. Its retained report is
`outer-preflight-negative-01.json`, SHA-256
`d14d1946733ec6786ff229c3b0bb98f562a28e079ce75356c1fea522e83b72dc`.
The reviewer separately admitted the literal-only external command correction.

The first actual owner invocation then rejected its fresh CPU sample at the
unchanged 85 percent threshold, after full input checks and before creating
output, a Job or a worker. No configure/compiler/guest started. The exact CPU
percentage was not recorded; only the threshold crossing is known. Its
retained report is `owner-resource-negative-01.json`, SHA-256
`37e313bbe127b0fb9fbf1dc88c58ce91032da6f47353d05f44eadea44166a6b1`.

The reviewer parked the lane until the other ESP build owner actually closed
and its resource release was reported, then conditionally admitted one
unchanged-owner invocation. Fresh checks found CPU 10 percent, zero compiler
backends/guests and adequate RAM/disk headroom. That invocation produced the
single accepted configure/Ninja family above. Both earlier negatives remain
negative, and no resource threshold was weakened or automatic retry performed.

See the [B1 contract](../plans/ESP32_FLASH_CACHE_B1.md) and the separately
prepared [R1 compatibility proposal](../plans/ESP32_FLASH_CACHE_R1.md).
