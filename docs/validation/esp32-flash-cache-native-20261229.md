# Flash-cache source review and pure-model N1 result

29 December 2026. The admitted N1 family passes all **nine ordinary and nine
NDEBUG pure C cases**. Both compiler children and both test children exit 0.
The QEMU main reviewer independently confirms the complete result and all
37,371 inputs. This is not a full-QEMU build, integrated timing result or
hardware qualification.

## Source review and preserved negatives

The original model candidate is `dae6b5e69ec50b59b1a7c0c5cc3a724860f33bfe`,
based on main `d21b4bcba6453b3f12d22bf254282f800f6c749f`. Main review found
that any temporary ESP32 machine finalizer could free global optional timing
state. Focused correction `8c67eeb92a29cf9fd36af7bc2eecf095a98fc02a` records
the exact initialized Object owner and checks identity before freeing it.
The later QOM temporary-instance oracle remains required; N1 never links or
executes this finalizer, so its pass is not evidence for that runtime property.

The N1 execution source is `849dabb0122c600cc599f427610daf49c2015cc4`.
Owner preparation was committed separately at `930c625f2a`, exact-argv gates
at `89f8b6ba7e`, and reader/source-namespace review corrections at `849dabb012`.
All required test operations, deadlines and collection gates use ordinary
always-on code rather than assertions.

The first three private capsules remain retained and **never executed**:

| Capsule | Retained preparation/review result |
| --- | --- |
| native-01 | Static JSON inspection found flattened PowerShell argument arrays before any owner/compiler/test start. |
| native-02 | Raw exported bytes differed from Git blobs because local `git archive` converted LF to CRLF. Filtered `git hash-object` equality alone had hidden the distinction. The positive handoff sentence was immediately withdrawn; no start occurred. |
| native-03 | Raw LF export and four commands were confirmed, but independent review withheld admission: reader termination was not explicitly checked and selected file pins did not exclude additional source-directory members. |

The native-04 owner explicitly requires ended reader threads, eight real
stdout/stderr EOFs, child/descendant/Job closure and complete pre/post source,
tool and System32-DLL namespace/hash equality. The archive uses per-command
`core.autocrlf=false` and `core.eol=lf`; every exported file matches its raw
Git blob without filters. No global Git configuration or protected payload was
changed to produce this equality.

## Exact admitted family and collection

The QEMU main reviewer admitted only native-04's two serial pure-module GCC
builds and their two serial test runs. Fresh pre-start inventory observed zero
QEMU guests and zero named compiler/Python actors; the shared positive guest
limit was 4. This family used zero guest slots, no SDK, device/serial, network,
audio, Flash/SD programming or installed-runtime write.

| Identity | SHA-256 |
| --- | --- |
| Reviewed plan | `8be9e3cc9ed91cd11f8890b6c75a2ddb5f528d97b069bce2975e7dc44ca06655` |
| LF owner source | `1d47374786f6cff538b79a9abfc1bb08d3cdc40bfc166078a61c741ef43975f0` |
| Actual owner result | `ff837887a5328d796d00b339ed2f04cc7508ff8797d74802fc687fa9617c994c` |
| Independent collection | `bf6cf1347c0c1a5d9d9c3931d553015ae7ea7d76b289b795985022a5749076a9` |
| Both actual native executables | `fb1e9235b81e5c9c3b9d8c50d6a741a86d653aed991e8c6e0c6ef40abaf5b9d0` |

The private source/tool/owner/plan/actual logs remain in this branch's ignored
`.build/flash-cache-native-04`. They are not included in publication. Selected
source archive members were checked against these immutable Git blobs:

| Source | Git blob |
| --- | --- |
| `hw/xtensa/esp32_flash_cache.c` | `b8f7c732fb06d486abba706aa5a20277a1c6dd94` |
| `include/hw/xtensa/esp32_flash_cache.h` | `252e402eec5e348a6fbbf876d694aba408a613e0` |
| `tests/unit/test-esp32-flash-cache.c` | `1c885dc31684698d40ae5e819ef19418fc5b4981` |
| Standalone `qemu/osdep.h` shim | `9e4148e7c10fb5c1fa6d2cbef4de7ce045f831ab` |

The owner rechecks all **37,371 files** and complete namespaces before and
after: 33,606 MinGW files, five exported source/shim/owner files, and 3,760
selected/system-DLL/owner/archive/runtime files. Both native products are
281,921 bytes and byte-identical. Both actual test stdout files contain exactly
`1..9` and nine `ok` records; every stderr file is empty. A separate PowerShell
reader rechecked these outputs and explicit result/closure fields.

Main's independent collection additionally rehashes all 37,371 current files,
verifies complete source/tool/System32-DLL membership, all five raw Git source
bindings, both actual products and every actual log. It confirms eight EOFs,
four reader closures, natural descendant/Job closure and all acceptance limits.
Its retained receipt is `esp32-flash-cache-native04-independent-collection-20261229.json`
under the primary checkout's ignored qualification evidence. Main catalog
commit `ed74eb004c` records this pure-module boundary; no source integration or
new publication follows from that local catalog update.

All four top-level processes started and returned terminal 0. No timeout,
forced cleanup or retry occurred. All reader threads ended, all eight pipe EOFs
were observed, every per-child active count and final Job active count is zero.
The Job collected 20 total processes including GCC descendants. Whole owner,
before/after hashing and child execution took 55.969614 seconds, within the
admitted 120-second family and 30-second top-level child bounds.

## Qualified scope and remaining work

The nine cases cover cold/warm/per-core behavior, 1,024-line capacity,
two-way conflict/LRU, split accesses and physical alias input, two-core refill
serialization, stable retries, peer hits during refill, pending invalidation,
new instruction IDs and invalid/overflow inputs. The service time used by the
oracle is synthetic 100 ns, not a physical Flash measurement.

The installed Xtensa executable remains SHA-256
`046c15751633d1336e8d7599d22566bfbd09562f061d0753abbae58c0d183bd1`.
Source worktree is clean at execution; all observed named actors are closed.
Primary checkout/index, other worktrees and consumer runtimes are untouched.

Full-machine compilation, QOM ownership behavior, applied-MMU resolution,
pre-effect CPU stalls, CCOUNT/CCOMPARE/timer ordering, ESP32/C3/S3 runtime
compatibility, host overhead and physical Flash fidelity remain unqualified.
They retain their separately reviewed finite B1/G1 gates in the
[validation proposal](../plans/ESP32_FLASH_CACHE_VALIDATION.md). No new build,
guest, benchmark, runtime promotion or publication follows from this N1 pass.
