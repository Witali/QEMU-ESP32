# R1 combined-tree compatibility capsule

Source inspection: 30 December 2026, combined production source in
`0d02cd80f667f062a6ebc245d654744fac3cec94`. B1's actual collected result is
`7d731903aa0b82a5583d209432bad982afc34dcf4128eedd6245c440cfa478d6`.
This proposal is neither an execution receipt nor runtime qualification.
Independent B1 collection is
`f72e3c332c86e1f8cf15673f63da29b68db22c2e2d30d90ec811cfa11e7d1dc7`.
Bind that receipt and exact product copies before freezing the manifest for
the main reviewer's decision.

The consumed first R1 family is closed and false; its four native positives
and empty-filter negative are recorded in the
[prefix collection](../validation/esp32-flash-cache-r1-prefix-20261230.md).
The source selectors below now include the executable's actual `.exe` suffix,
as required by `qtest_get_arch`, and route C3 to the RISC-V product. This source
correction does not modify either frozen R1 or A1 capsule. A later remainder
must reuse the four accepted native positives without rerunning them and bind
its own finite command graph and independently reviewed Job accounting contract
after A1. The full-family owner below is not admitted for another invocation.

Reuse the existing assigned-before-resume Job/EOF/reader owner, isolated native
startup and separate explicit child environments. No compiler, SDK, installed
runtime change, hardware actor or host performance sample belongs to R1.

## Proposed exact functional scope

| Family | Source oracle | QEMU process starts |
| --- | --- | ---: |
| Four B1 native units | Cache TAP 9, timing TAP 16, RGB 4,430 checked operations, GDMA 19,875 checked operations | 0 |
| Eleven exact C qtest leaves | Each TAP 1, no skip/empty filter; one ordinary target case and one `machine none` registration inventory per invocation | 22 |
| ESP32 clock/stall | Existing stopped-QTest clock/IRQ and synthetic dual-core TCG clock/core-release phases | 2 |
| ESP32 CPENABLE | Existing generated ROM, two cores, per-core and system reset | 1 |
| ESP32 default/cycle modes | Normal, clock, CCOMPARE edges, WAITI/IRQ, busy IRQ, peripheral timers, dependency/reset in each of single/multi TCG | 14 |
| ESP32 panel | Four existing startup rejections, three existing panels at four rotations | 16 |
| RGB integration | Supported 16/32-bit formats, visible odd-width pixels, surface dimensions and system reset on ESP32/S3 | 2 |
| C2/C3 ISA/IRQ | Existing generated RV32 program, exact ISA/IRQ order/marker before and after reset, retained output | 2 |
| S3 MTTCG MMU | Existing guest-writer controller, two distinct vCPU threads, 64 remaps and values | 1 |
| Total | No retries; a setup failure is not an executed model case | 60 |

These are QEMU process counts, including four startup negatives and eleven
inventory probes, rather than a claim that all 60 execute guest instructions.
Only one QEMU is live within this serial controller family at a time. This is
a per-family bound; other independent functional lanes may use the remaining
slots up to the current shared positive `QEMU_MAX_CONCURRENT` value.

The eleven leaf names, each one separate `esp-qtest --tap -v -p <leaf>`
invocation. Verbose mode records the existing registration-probe and target
launch arguments without adding any test or guest:

```text
/riscv32.exe/esp/gdma/esp32c3/eof
/riscv32.exe/esp/gdma/esp32c3/bus-error
/riscv32.exe/esp/gdma/esp32c3/reset-start
/riscv32.exe/esp/clock/esp32c3/bt-registers
/riscv32.exe/esp/intmatrix/esp32c3/raw-status
/riscv32.exe/esp/systimer/esp32c3/deadline
/riscv32.exe/esp/systimer/esp32c3/late-target
/riscv32.exe/esp/systimer/esp32c3/period-rearm
/xtensa.exe/esp/gdma/esp32s3/eof
/xtensa.exe/esp/gdma/esp32s3/psram
/xtensa.exe/esp/gdma/esp32s3/reach
```

All live DMA cases use the existing finite normal EOF/transfer/reachability,
bus-error and reset contracts. Cyclic/malformed walk regression stays in the
bounded native GDMA mock, never in a live emulator. No SHA/crypto test is selected.

## Product/runtime preparation after B1

Copy the seven exact B1 products into a fresh owned runtime stage and bind each
copy to the independently collected product SHA. Preserve the original B1
output and its generated bundle. Do not rename or repair that output. A fresh
stage has no `qemu-bundle`; explicitly bind its content and lookup assumptions.
Copy only the four installed classic/C3/S3 ROM files required by these cases,
record their source/copy hashes, and preserve all installed controls.

Use explicit `-L` with existing Python controllers. For C qtest, its source
uses `QTEST_QEMU_BINARY` as the executable identity and launches registration
inventory automatically. If its API cannot carry an explicit ROM argument,
copy hash-bound ROM snapshots into each fresh output working directory before
launch and verify them afterward, following the documented current-directory
ROM lookup. Bind exact working directories and TEMP/socket roots. No executable
discovery/list/help command is an implicit permission beyond these eleven
source-enumerated registration probes.

The cycle worker selects existing correctness functions directly. It does not
invoke the full cycle runner's paced/benchmark/grant/performance graph. Default
normal runs omit cycle mode; selected cycle runs keep Flash timing off. No
wall-time result is a cache overhead or physical latency measurement.

The existing panel main relies on its stopped-QTest close method to terminate
an owned process. Reuse its unchanged functional `check` oracle with a small
reviewed lifecycle adapter: explicit QMP quit/terminal0 before close, actual
EOF and ended reader/watcher, no terminate/kill cleanup on success. Keep the
original negative rather than treating its process-closure policy as proof of
natural QMP exit. The adapter also checks the SPI transaction bound using
ordinary code before calling the existing helper's debug assertion.
Its nonce machine name is checked through QMP before the functional oracle
or quit command. Cleanup remains confined to the directly created process.

The owner reuses the unchanged N1 `child` implementation for all creation,
assignment-before-resume, capture and process/reader/Job collection. Its command
constants construct all 22 entries and must equal the declarative manifest.
Read-only Toolhelp snapshots count live `qemu-system-*` processes across chats
before guest-bearing commands and before each Python-controller guest. The
shared configuration must remain the reviewed positive integer. These checks
permit other functional owners up to that limit; the family requests one slot
from the coordinator and never terminates another owner's process.

Python controller launches must already select `-nic none`. Their observer
retains existing explicit audio selections and appends `-audio none` when
neither audio option is present. Actual bound arguments are recorded. The
bound QEMU source does not provide the previously considered legacy
`QEMU_AUDIO_DRV` fallback, so the proposal does not rely on that environment
variable. C qtest already supplies `-audio none`. As directed by the main
reviewer's source-scope disposition, R1 retains its actual implicit nic/user
network constructor. These fixed leaves use the QTest accelerator and execute
no guest CPU instructions; timer cases explicitly step virtual time. R1 adds
no host forwarding, connectivity workload or packet-success oracle, and makes
no network-backend-free claim for those C invocations. This disposition does
not itself admit test execution.

## Required collection and boundaries

Proposed top-level commands: 4 native, 11 qtest, 7 Python controller families = 22.
One root Job, at most 8 active members, at most 1 active QEMU in this family,
1,800 seconds whole owner including input collection, 180 seconds reserved for
postcollection, 30 seconds per native/qtest command, 60/45/240/240/60/45/45 seconds
for clock/CPENABLE/cycles/panels/RGB/RISC-V/S3-MMU, and 8 MiB per captured stream.
The expected Job total is 82 processes if the selected controllers launch only their
source-enumerated actors. Any extra/missing actor requires classification;
it cannot be silently accepted by this draft.

Require actual terminal zero, expected positive case/output counts, natural
QMP/monitor shutdown, actual pipe EOF and ended readers/watchers, final Job 0,
unchanged complete input/product/ROM/tool namespaces and preserved negatives.
Freeze and review exact commands, worker source, all dependencies, resource
snapshot and shared-slot reservation after actual B1 collection. Native timing
is the existing assertion-enabled unit, not a new NDEBUG acceptance claim.

R1 cannot qualify opt-in cache MMU/CPU integration, temporary-QOM ownership,
pre-effect stalls or modeled timer ordering. The separately prepared G1 source
oracle and admission remain required for those properties. Physical timing
calibration and host overhead remain separate scopes.
