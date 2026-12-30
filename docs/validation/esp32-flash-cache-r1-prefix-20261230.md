# R1 native positives and empty-filter negative

The first source-bound R1 family stopped at its first unexpected outcome.
Production source is `0d02cd80f667f062a6ebc245d654744fac3cec94`; validation
source is `4f39c06dc4228d88ae56d9c4fc7bc9c66cdeff04`. The manifest is
`9b7968919c771c9089f2f47b0d9be135d9e18cb72f7d553bd5a664f565cd37c0`.

Independent file-only collection accepts these completed native positives:

| Existing B1 product | Collected oracle |
| --- | --- |
| Cache unit | TAP 9, all nine ordinary checks passed |
| Timing unit | TAP 16, assertion-enabled build |
| RGB unit | 4,430 checked operations, 24 rejected inputs |
| GDMA unit | 19,875 checked operations, bounded mock I/O |

Each native child naturally exited zero with actual stdout/stderr EOF, ended
readers and no active Job members. These results do not execute opt-in QEMU
cache/MMU/CPU integration or live malformed DMA descriptors.

The next command was `esp-qtest --tap -v -p
/riscv32/esp/gdma/esp32c3/eof`, using the literal environment executable
`qemu-system-riscv32.exe`. It naturally exited zero, but stdout was TAP version
14, a seed and `1..0`: zero selected tests. Its stderr retained one
`machine none` query-machines/QMP-quit transcript. The intended C3 leaf did
not execute, and no later controller started.

At immutable source `0d02cd80f6`, `tests/qtest/libqtest.c:931` implements
`qtest_get_arch` by returning the suffix after the executable's last hyphen;
it does not strip `.exe`. The registration functions at lines 1205 and 1212
prepend that actual architecture to their suffixes. The consumed Windows name
therefore differs from the proposed filter. The ordinary positive-count gate
correctly rejected the empty plan. The source/admission review missed this
namespace derivation; no device/model failure is inferred. The focused later
selectors must retain the `.exe` component and preserve this negative.

The report remains `passed=false`, SHA-256
`f5bcdbe8c5ff65c2694a9b117c863d2146adffaf3678a420a2a9d1088e33549b`.
All 49,242 input pins remained unchanged, the five direct children naturally
exited zero, all ten captured streams reached EOF and their readers ended.
Final Job active count is zero; no timeout or forced cleanup occurred.

The reported Job total is **11**, an accounting value whose actor explanation
is pending. It is not a proven guest-start count. Do not replace it with the
planned 82 or silently infer helper identities. The [accounting diagnostic
proposal](../plans/ESP32_FLASH_CACHE_ACCOUNTING.md) is separately reviewed
before any new actor starts.

Independent receipt
`esp32-flash-cache-r1-01-independent-negative-collection-20261230.json`, in the
established project-local review directory, has SHA-256
`da6cfe0b450b5ae85052b6d2d2ff4793b578b5a668b657e595f3caf9b4f1cc54`.
It accepts the four positive oracles and the false/zero-selected-test prefix,
not ESP32/C3/S3 compatibility or a following family. Current transcript hashes
were collected after closure, rather than recorded at the historical closure
instant. No installed runtime or B1 product was changed or rebuilt.
