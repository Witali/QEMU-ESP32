# Flash-cache source authority after main synchronization

30 December 2026. Source/index ownership returned after the coordinator's
normal merges. Read-only inspection found a clean Flash-cache worktree at
`63209bb4150efb6b6abc4a152eb25acb4f8a6923`. No compiler, metadata-executing
helper, SDK, native test, guest, benchmark, device operation or runtime update
ran during this inspection and source preparation.

## Exact combined source

The latest merge has parents
`22008757e62fff9fd6f1fe415928fe2791a5a81e` and
`3016613a7bd3ee725f6b28f949d55c2e2d760c49`.
The first parent already contains the earlier main Wi-Fi corrections. The
second contributes these additional production fixes and their documentation,
test sources and Meson registrations:

| Change | Immutable implementation commit |
| --- | --- |
| RGB surface bounds | `b8d2182459e9b612a335e7aafd8b5ec75d58f869` |
| GDMA walk termination | `04ddd3dd2e73c6e8cfb4ae3ab33c8ad60e58a580` |
| Earlier Wi-Fi bounds | `ff51e472d32f872940543e6f4c767bcdae45fdbd` |
| Earlier Wi-Fi receive ownership | `2b7751e57d253bff26df17ab76140c2cb0c0a1db` |

Current combined-tree production/test blobs include:

| Path | Git blob at the inspected HEAD |
| --- | --- |
| `hw/display/esp_rgb.c` | `260d4d4b45f2c0a6fb5f03ad5b8a305d5cba298c` |
| `hw/dma/esp_gdma.c` | `e781411c4b31dbf59566d9aa7b10ab4259f2f068` |
| `tests/unit/test-esp-rgb.c` | `c59f39ca6196a4ac991fe7605cd73e22d14ad989` |
| `tests/unit/test-esp-gdma.c` | `6b7de1bce72e430a13b0d94cea829dd44b02ac7e` |
| `tests/unit/meson.build` | `935ca3bc82c2b5e804146d2a98040a7ce8b92aab` |
| `tools/test_esp_rgb.py` | `469afa27890cb107e03f1c95b51d190fc21b85af` |
| `tools/test_esp_gdma.py` | `8c0671722c2fd20cdc8818652a544eabf54265e7` |

Against N1 source `849dabb0122c600cc599f427610daf49c2015cc4`, the Flash-cache
production files, headers, standalone test, native owner and Xtensa build
registration are unchanged. The existing `test-esp32-flash-cache` Meson entry
is retained. This comparison concerns source identity; it does not extend
the N1 qualification to the newly combined system implementation.

## Shared contracts for the next candidate

The main owners' [RGB report](esp-rgb-surface-bounds.md) and
[GDMA report](esp-gdma-walks.md) were read as source-bound evidence. Their
recorded tests were not rerun or independently recollected by this lane.

- RGB is instantiated by classic ESP32 and ESP32-S3, not ESP32-C3. Preserve
  their existing mappings/console selection, valid 16/32-bit rendering,
  packed source rows, actual surface stride, update consumption and reset/
  invalidation ordering. A later cache candidate must contain the corrected
  RGB implementation, including when the new cache option is off.
- Shared GDMA belongs to the C2/C3/S3 and other declared adapters. Classic
  ESP32's SPI/I2S DMA remains separate. Preserve the existing channel/register,
  clock/reset and IRQ contracts, transfer completion and temporary-state
  ownership. Cache-refill timing must not infer DMA equivalence from a shared
  peripheral name or replace these corrected paths.
- The added native RGB/GDMA test registrations have configuration/linker
  availability conditions. A missing target or empty filtered run cannot be
  reported as a passed regression. Keep required checks always on and bind
  actual executed cases to the reviewed fixture. Full QEMU's build contract
  is distinct from the standalone Flash module's NDEBUG comparison.

Any B1 build intended to qualify this tree must pin the whole actual source
snapshot, including the RGB/GDMA authority above and the earlier Wi-Fi fixes.
Prior main security-validation binaries do not contain this Flash-cache
candidate and cannot be substituted for a fresh combined-tree product.
Conversely, the old installed executable is not the source identity of this
moving checkout. Actual ESP32/C3/S3 compatibility, normal rendering/reset and
applicable DMA regressions still need a separately reviewed finite capsule.
This document adds no live malformed-input or vulnerability-reproduction case.

## Preserved results and next gate

The [N1 result](esp32-flash-cache-native-20261229.md) remains bound to its
original source and exact admitted native-04 capsule. Only the recorded
plan/result artifacts were rehashed here; this is not a fresh qualification
of every tool/OS input from the historical run:

| Protected artifact | Unchanged SHA-256 |
| --- | --- |
| Native-04 plan | `8be9e3cc9ed91cd11f8890b6c75a2ddb5f528d97b069bce2975e7dc44ca06655` |
| Native-04 result | `ff837887a5328d796d00b339ed2f04cc7508ff8797d74802fc687fa9617c994c` |
| Installed Xtensa executable | `046c15751633d1336e8d7599d22566bfbd09562f061d0753abbae58c0d183bd1` |

Frozen cases, current products and installed/consumer-pinned runtimes were
not modified. No new test outcome, physical-cache calibration, integration or
publication is claimed. Fast-default behavior and the explicit approximation
limits remain the feature contract.

Source preparation may continue on this branch. Before any B1 or G1 start,
review a fresh immutable source/tool/command/resource proposal against the
actual then-current HEAD with the QEMU main reviewer. All earlier execution
admissions were finite and are not reusable authority for this new tree.
