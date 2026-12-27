# Espressif upstream migration result, 27 December 2026

Subsequent explicit user authorization promoted the qualified binaries into
the local installation with complete backup and tested rollback; see the
[installation record](QEMU_RUNTIME_INSTALLATION_20261227.md). The migration
checkpoint below preserves its original scope and runtime identities.

The complete pinned upstream history is integrated in the isolated topic
branch and the required Windows source-migration validation is collected.
Local main integration completed as `e57ec974ec836d7e3bb351c532f45c2c742cb838`; the main journal records the final transaction.
This result preserves the previous installed and consumer-qualified runtimes.

## Exact source and runtime identities

| Component | Identity |
| --- | --- |
| Original local implementation | `675c876f85ba73e5bec93154ce0d013aa206b4bc` |
| Common upstream base | `40edccac415693c5130f91c01d84176ae6008566` |
| Authoritative upstream | `https://github.com/espressif/qemu`, `esp-develop` |
| Upstream checked 27 December | `093b0c343e5457f16ead57d89cf2a75361cf3acf`, committed 20 November 2026 |
| Latest checked release | `esp-develop-9.2.2-20261109`, peeled `7411393a2f61e6f0b05af00276d30780769e0839` |
| Merge of pinned upstream | `da27c32aa5176f01ebb3522bb83dce26e85a7d53` |
| Final emulator correction source | `3ad918615282ad20f1999690a5227b636e990fe4` |
| Final S3 regression source | `a117395d4400205cf84dac84d93df79e247f71a7` |
| Xtensa build source | `97fd0505fa481ebbabfcee2df3d2b3e6069ffd8c` |
| Xtensa SHA-256 | `046c15751633d1336e8d7599d22566bfbd09562f061d0753abbae58c0d183bd1` |
| RISC-V32 SHA-256 | `c73fae968fb452c78a55fddd2057f675fb458123167d0310b87120037c4e3f8d` |
| ESP C driver SHA-256 | `a312678ae4150b2cd405d0cf0400d35236f5dfe8c24359f258c8c947b6f737e1` |

The remote named `origin` is the local fork, not the original Espressif
repository. Upstream server identity/default branch and exact release/commit
metadata were verified during the audit. Tracking refs/tags remain the
recorded historical snapshot; fetching exact objects did not replace them.

Build07 compiled both Windows targets and the ESP driver offline, with SDL,
static local slirp, gcrypt, pixman and internal FDT. Build10 compiled only
the final three CLIC adapters and relinked a separate RISC-V executable with
the other Build07 objects/libraries unchanged. Its GCC response file and
complete expanded argv are retained. Package/version/configuration metadata
deliberately remains `esp-upstream-97fd0505fa`; the source and binary hashes
above identify the corrected runtime. Xtensa/shared/header implementation
paths did not change after Build07. No installed executable was replaced.

All archived inputs, exact commands, logs, receipts and candidates remain
under `.worktree/upstream-20261120/.build/upstream-*`. The final runtime
capsule is `upstream-final11/bin`, with task-local copies of existing ROM
fixtures; it does not alter `bin`, `share` or consumer worktrees.

The [canonical final receipt](validation/upstream-final-20261227.json)
binds all selected batches and their input/log/product hashes. Earlier
negative receipts and capsules remain unchanged. Every collected batch has
zero changed input pins, no outer timeout and final private Job count zero.
Individual successful ESP/guest fixtures use natural QMP/HMP exits; older
paused-MMIO helpers retain their documented owned termination method.

## Corrective adaptations and useful upstream fixes

| Scope | Source/specification assessment and result |
| --- | --- |
| TIMG rate/phase | Initial S3/C3 tests gave 12200 instead of 12207 ticks after 10 virtual seconds at 80 MHz/65536. C3 TRM 11.2.1 requires the integer prescaler, not rounded integer-Hz output. `f685980d34` retains source Hz/divider and phase, rounds deadlines up and bounds distant alarms. Both-chip long-rate, frequent-read, reset/IRQ-clear and 37/38 ns boundary checks pass. Classic ESP32 has a separate timer implementation. |
| C3 MPP | Upstream's reserved-bit mask still rejected writing the low MPP bit alone. C3 TRM register 1.5 ties the upper bit to the writable lower bit. `97fd0505fa` applies a C3-only rule before generic WARL legalization. All-ones/zero/each-bit and system-reset phases pass; other CPUs retain their own rules. |
| Windows CLIC | On LLP64, `BIT(line)` aliases high lines because `unsigned long` is 32-bit. C5/C61/H4 enable 33 read as enabling untouched 1; P4 was a passing control. Official IDF v6.1.1 indexed IE/ATTR definitions require independent controls. `3ad9186152` uses `BIT_ULL`, matching P4/shared CPU. Lines 33/40/44/47, their low partners and byte writes pass on all four models. |
| UART | Upstream FIFO reset/ring/optional overflow are adapted to the existing FULL/TOUT latches and default/fast pacing. Classic/C3/S3 reset, opt-in overflow and incompatible-option controls, refill-tail acknowledgement and the ASCII keyboard path pass. This path is not Bluetooth HID. |
| GDMA/SYSTIMER/status | Actual C3/S3 adapters pass descriptor EOF/data, first bus-error/no-overwrite, pending reset, PSRAM/reach, raw source status/reset,62/63ns deadline, immediate recent-past target and periodic rearm. The undocumented upstream10-us late-alarm grace is excluded per C3 TRM 10.4.2. |
| SPI/flash | Combine explicit C3 mode phase and dummy rounding with existing manufacturer QE and input-delay conventions. Both flash families pass nine phase cases each; classic delay0 and25 each pass 391 MMIO checks. S3 chip-select/PSRAM-wrap and SD latency tests pass. An automatic merge's five duplicate GD case labels were fixed after the preserved compiler negative. |
| CPU clocks/reset | Existing local CCOUNT continuity and stall-release patches already match upstream intent. Clock/stall and both-core CPENABLE/reset tests pass, including peer sentinels. CPENABLE=0xff is retained as upstream empirical compatibility, not an independently documented TRM reset value. |
| Generic IOMMU/TLB | Owner-thread invalidation matches QEMU MTTCG design. Two S3 TCG cores observe all 64 and 1024 requested flash-page switches when core0 performs the MMIO write. The separate concurrent host-QTest MMIO diagnostic has a retained stale-page negative; its cause remains unqualified. It is not labelled a firmware regression or a proof against all races. |
| SHA224 | The official IDF SHA HAL saves/restores eight internal state words. The interleaved C3 functional known-answer/context test passes. This is functional compatibility, not cryptanalytic or security qualification. |
| Bluetooth registers | Divider register masks/reset/readback are retained and C3-tested. No upstream HCI, radio, pairing or HID controller is established by those registers. The optional diagnostic keyboard model is a separate workstream. |

Official references and source-bound limitations are recorded in the
[111-commit review matrix](validation/upstream-commits-20261227.json) and
[contract notes](UPSTREAM_SPEC_REVIEW_20261227.md). Those records distinguish
adapted fixes, already-equivalent local patches, initial new-platform models,
empirical behavior and source-only platform/CI review. No row remains pending
disposition. This is not a claim that every new-chip peripheral is complete.

## Collected regression coverage

* Full Build07 ESP smoke: 43 commands pass, including both target inventories
  and prepared synthetic controllers. Final11 repeats the inventories plus
  corrected CLIC and both C2/C3 IRQ/ISA modes:45 of 46 pass; the debug-injection
  S3 negative is retained separately. The firmware-path replacement passes
  both the64-switch and predefined1024-switch cases (IOMMU12/13).
* Classic clock/stall, C2/C3 IRQ/ISA twice across reset with and without
  icount, UART default/off/fast/refill-tail, ASCII keyboard,274-case classic
  compatibility, modular SPI/LCD/SD and SD latency pass.
* Both SPI input-delay settings pass 391 checks each after refreshing the
  test's single exact helper pin. The complete helper change `acee70fb2b`
  only adjusts expected QMP-close handling; its274 MMIO oracles are unchanged.
* Current DAC timeline drain/IRQ/reset:6 cases pass. Bounded FIFO/held output:
  11 cases pass. PCM scalar/format/gain:9 cases pass. DPORT I2S reset passes.
  The legacy payload-only expectation remains a negative for old binaries,
  exactly as documented in `ESP32_DAC_FIFO_TIMING.md`; it does not select a
  different emulator mode. The audio implementation is byte-identical to
  starting main and consumer-qualified source remains preserved.
* Panels/rotations/reset, both PCF expanders and synthetic input isolation pass.
* Existing scheduler suite passes. All 513 LX6 entries pass in step/single/multi
  (1539 runs) with retained independent disassembly verification ; 120 extension
  stimuli pass in all three modes, plus ordinary TCG dependency controls.
* Native timing:16 cases. Full-state slirp port leases/migration:10 cases.
  Virtual DHCP:351 cases,905 guards and10000 non-DHCP packets. Real loopback
  slirp backend accept/migration/peer-port rebind passes with natural QMP exits.
  Service/profile options also pass. No external service or radio is used.

No host elapsed-time or single/multi ratio is interpreted as a performance
improvement. Audio checks use synthetic samples and a task-local WAV backend,
with no system speaker/microphone/volume operation. No new SDK, compiler,
dependency or emulator installation occurred.

## Preservation, scope and residual limits

All 35 source overlaps have exact base/local/upstream/merge/final blob IDs
and a recorded resolution/test disposition. Six final overlap blobs remain
byte-identical to starting local main. Among 677 local-only changed paths,
675 remain byte-identical; the only two changes are test harnesses (SPI
helper pin and natural completion of both slirp migration controls).
No local-only emulator implementation was replaced.

New C5/C6/C61/H2/H4/P4 support remains initial. Machine initialization and
addressed shared/register fixes do not qualify every IRQ/vector, ROM/SDK,
DMA, analog-ready/reset or crypto behavior. PMA/upper-PMP/DSP/loop storage
does not imply full enforcement or instruction support. The shared new-chip
cycle-yield path is not a complete new dual-core timing qualification. S3's
20-ms cross-core reset hold is an approximation. Other-host CI jobs were not
run. These limits are deliberate recorded boundaries, not new capabilities
inferred from commit titles.

Preserved consumer identities: FIFO source
`204c719d65cdc8892dcbd2143a9d217d89a6c104`, binary SHA-256
`b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf`;
C3 source `6d8606eb86593b066d418c6c4cede317ca0722d0`. Neither their binaries
nor PowerManga contracts are automatically updated by a local main merge.
Installed-root binary SHA-256 remains
`2d9df6b4d9b9717da0ecfb416bcff2d5ec0ac61692083df336f0f15a8dd21ecd`.
Old refs, worktrees and negative evidence are retained; nothing is pushed,
published or uploaded, and this lane accessed no physical device or COM port.

Rollback/review anchor is pre-integration main (documentation tip recorded
in the main journal), with original implementation `675c876f85ba`. Reverting
or selecting another runtime is a separate deliberate action. Source main
integration does not promote any runtime to consumer qualification.
