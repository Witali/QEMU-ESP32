# ESP8266 external-source review and reuse plan

**Status: resumed by the active goal continuation on 1 January 2027.** The
saved pause checkpoint remains in history. The
[current source matrix](ESP8266_SOURCE_REUSE_MATRIX.md) records actual checked
contracts, adaptations and deferred passes. Earlier cases remain immutable;
new execution requires its own fresh finite source/product-bound case.

The initial MAC/PHY-specific pass and its bounded software-word implementation
are now [collected](ESP8266_MAC_PHY_CONTROL.md): 72 C tests, eighteen
compatibility controllers, full Hello +/-2% and both station diagnostics.
The next supplied-input station access is `0x60000594`. This does not complete
the broader RF/calibration, remaining repository or networking passes below.

The preceding [PBUS mode/control review](ESP8266_PBUS_CONTROL.md) is collected
with 75 C cases, eighteen controllers, full Hello +/-2% and both diagnostics.
The initial mode read passes under its independent option; packed transfer
was its next boundary. The original advisory C-count66 is kept
distinct from actual75. When deriving another capsule, refresh every advisory
count and bind its actual constructor, selected source and executable oracle;
never edit a frozen case to repair a caption during execution.

The [synthetic PBUS transfer successor](ESP8266_PBUS_TRANSFER.md) is now
collected with 78 C tests, eighteen preceding controllers, the actual-ROM
component, five startup rejections and full Hello +/-2%. It declares its
mirroring/latency assumptions and advances station to internal-I2C write32
`0x60000d04`, host 1/block `0x62`/register 0. At that checkpoint the next pass was to join
that actual SDK path to ROM packing and any community corroboration without
aliasing the existing even-host model slots. Physical analog/RF effects,
networking and the broader repository passes remain open.

The [host1 successor](ESP8266_RF_I2C_HOST1.md) now joins that SDK/ROM contract
and qualifies the explicit four-control-byte subset with 81 C cases, composed
compatibility and full Hello +/-2%. An actual station command completes and
the next read is `0x60009a2c`, PC `0x40258c8d` in `stop_dig_rx`, confirmed by
the first generic log and exact instruction/effective address. Review that
word's accesses and surrounding state next. Source names and community RF
interpretations remain hypotheses until the ESP8266 evidence supports them.

The [RX successor](ESP8266_DIG_RX_CONTROL.md) now qualifies that software
read/clear/restore subset and the separate SDK bit0 toggle, with 84 C cases,
the complete 25-row graph, actual SDK leaf execution and full Hello +/-2%.
The original cross-phase-counter negative is preserved and reassessed only
from its real completion-before-rejection event data. Enabled RX advances to
host1/block62/register1 at `0x60000d04`, PC `0x4010481a`, without a generic
MMIO field. Review this actual tuple/caller next; do not substitute the older
host0/block63 SDM name or broaden the bank from a related-chip analogy.

## Starting checkpoint

* Existing branch/worktree: `codex/esp8266-integration`, under the established
  repository-local worktree directory. Source/reference baseline:
  `95121f54b61e36216f0825071a5fab323318988d`; tested implementation:
  `0dd1189fc858c30a4670792109a006f8c781ff0c`.
* [Collected qualification](validation/esp8266-rf-init-field.json): 70 C tests,
  eighteen compatibility controllers and the complete unchanged Hello World
  restart cycle. All eleven accepted-UART-LF virtual delays pass +/-2%, with
  two ordered ROM entries and two greetings. Physical timing is separate.
* The official station, with the already documented synthetic profiles,
  reaches a 32-bit read at `0x3ff20c70`, PC `0x40257d24`. Initialization,
  association, DHCP and packet acceptance remain open. Earlier negatives and
  disabled-profile faults stay attached to their original source/products.
* Community source calls this word `MAC_PHY_CTRL`. This name is a lead, not
  a verified hardware contract. The retained SDK diagnostic sequence reads
  that address, clears bit1 with AND `-3`, and writes it back. Hardware effects,
  reset value and synchronization remain to be established.
* Installed and consumer-pinned runtimes, physical firmware, old evidence and
  other chip implementations remain untouched. No new actor is live in this
  lane at the pause checkpoint.

## Authority and review method

Prefer official ESP8266 documentation, then verified ESP8266 SDK/ROM
instructions, contextual board observations, independent ESP8266 code, and
finally ESP32/C3/S3 analogies. A matching name, address or successful boot is
insufficient evidence for bit semantics, reset state, IRQs or timing.

For each candidate, record the exact repository revision, file, license and
the actual implemented body. Separate code, declarations, TODO/comment-only
function names, generated listings and proprietary archives. Pin later source
updates separately; do not silently replace the revisions already inspected
in the [reference catalog](ESP8266_ROM_SOURCE_REFERENCES.md).

Read external code as evidence. A bare-metal driver writes hardware; a QEMU
device responds to those writes. Reusing driver code does not automatically
implement the opposite side of that interface. Prefer verified constants,
access sequences, register relationships and test cases. Copy a helper only
when its license, attribution, dependencies and device-side contract fit.

## Ordered repository passes

| Order | Repository / pinned starting point | Specific work on resumption | Required output |
| --- | --- | --- | --- |
| 1 | `23watejona/teatime-os`, `0cd0483f53f2210a2745c47980c0a5461e175d97` | Review `src/include/wifi_regs.h`, `src/device/wifi/wifi_rf.c`, `wifi_pbus.c`, `wifi_clk.c` and `rf_i2c.c`. Start with every `MAC_PHY_CTRL` access; compare masks, call order and surrounding state against the retained SDK. Then trace PBUS command/status/data and clock dependencies. MIT was checked; preserve attribution for any later copied code. | Per-register access table and a bounded contract proposal for `0x3ff20c70`; classify each claimed field as confirmed, inferred or unsupported. Do not import unrelated scheduler/application/network code. |
| 2 | `pvvx/esp8266web`, `0de8a993c04ea6c8dfdef391dd1a1e7fec6466da` | Review `info/libs/phy/phy.c`, `phy_chip_v6.c`, `phy_sleep.c`, `app/sdklib/phy`, `include/bios/rom_phy.h` and relevant register headers. Compare SDK versions and active bodies; distinguish comment-only names from definitions. Check file-level provenance before treating root Unlicense as sufficient. Proprietary SDK archives remain dependencies, not source. | Independent corroboration or contradiction of the first pass, with exact functions/fields and license disposition. No binary archive or unreviewed source import. |
| 3 | `trebisky/esp8266`, `0c6011451cb06de4c047147022a8e7ec741a28d5` | Review `reverse/bootrom/boot.txt`, symbols, hints and the postprocessing description. Match the actual ROM bytes/revision and instruction boundaries against our retained complete listing. Use current `boot.txt`; do not substitute the retained old listing. | Checked function/access cross-references and possible corrections to comments. Do not replace our verified listing or adopt uncertain decoding as a hardware fact. Reuse licensing still needs review. |
| 4 | Richard Burton's reconstructed `Cache_Read_Enable` | Compare the published C access sequence to our mask ROM and existing ESP8266 cache/SPI implementation. Check bank selection, flush/ready observations and boundaries against the existing tests. Establish reuse rights before copying code. | Additional cache test ideas or documented differences; preserve existing SPI/DIO/QIO contracts. No cache rewrite merely to match the article. |
| 5 | `esp32-open-mac` and its QEMU work, then the local ESP32/C3/S3 models | Freeze exact revisions/licenses first. Compare virtual AP/backend organization, DMA descriptor ownership, RX/TX completion and interrupt delivery. Review only what is needed for an emulator station frontend. Existing C3 radio latches and ESP32 Ethernet do not establish ESP8266 MMIO semantics. | Shared-infrastructure reuse candidates and an explicit chip-specific adapter boundary. No imported reset values, readiness flags or descriptor layouts based on chip ancestry. |
| Reference only | `jcmvbkbc/esp-elf-rom`, official `espressif/esp-rom-elfs` | Use symbol/provenance/container information where relevant. These provide converters or object files, not a confirmed original ESP8266 C source tree. | Navigation and provenance notes; no new ROM download or ROM replacement needed for this review. |

Do not expand the pass into radio injection, security weakening, cryptographic
research, third-party firmware acquisition or live association experiments.
Those are not needed to establish ordinary device-side register contracts.

## Consolidated review artifact

Create one source matrix, rather than another general link list. Each row
must include: repository/revision/file, function, address and width, mask/value,
read/write order, dependency and reset/IRQ/timing claims, matching SDK/ROM
instructions, conflicts, confidence, license and disposition. Dispositions are
`adapt`, `reference only`, `needs evidence` or `out of scope`.

Also draw a small dependency map from clock/analog-I2C/PBUS setup through PHY,
MAC/DMA/IRQ and station startup. Mark which edges are proven software order,
which are hardware hypotheses and which are already tested in QEMU. Do not
label a firmware path as completed merely because its register accesses no
longer fault.

## First finite implementation after the review

1. Resolve the `0x3ff20c70` read/clear-bit1/write sequence and all known accesses
   before changing behavior. Check the real existing device files:
   `hw/timer/esp8266_wdev.c` and `include/hw/timer/esp8266_wdev.h`, plus board
   mapping and existing WDEV tests. Keep timer/NMI state independent.
2. If only a software-readback subset is established, keep it explicitly
   approximate and independently enabled, with a declared synthetic input.
   Preserve unrelated bits, startup-only settings and the chosen reset policy.
   Never infer radio/clock readiness, completion or an IRQ from a name.
3. Keep the existing QEMU layout: SoC/board in `hw/xtensa`, device and headers
   in their appropriate `hw`/`include/hw` categories, existing Meson/Kconfig
   and test tools. No duplicate CPU interpreter or new build framework.
4. Add independent-oracle controls for enabled/disabled modes, bit1 initially
   clear/set, preservation of other fields, idempotence, rejected writes and
   access widths, reset and no fabricated IRQ/time/CPU-reset effects. Required
   operations and verdicts stay in ordinary always-on code, including under
   optimized Python. Use meaningful names only when the evidence supports them.
5. Freeze a fresh finite source/tool/argv/output packet. Reuse retained objects
   only with exact source/header/compile/link provenance. The established small
   serial compiler family may suffice; assess a larger build only if the real
   dependency scope requires it. Refresh actual resources/holds and coordinate
   conflicting physical windows under the existing workflow.
6. Bind tests to actual collected products: affected component controls,
   meaningful existing-model regressions, unchanged full Hello World with
   eleven +/-2% virtual delays and ordered ROM restart, then official station
   diagnostics with default versus explicit approximation. Preserve all first
   negatives and actual collection/closure state; no identical blind retry.
7. Record the next actual blocker and stop the finite case there. A clean
   diagnostic is separate from initialization, association, DHCP and packet
   exchange. Do not turn this into unconditional acceptance of unknown MMIO.

If a necessary hardware fact remains unresolved, first state the exact missing
observation. A later board reference must bind its software phase, addresses,
widths, operations and recovery/closure. ROM-loader state is not an active-SDK
or cold-reset specification. Any programming transaction must retain its
reviewed preimage/readback/restore boundary. Raw board values, UART, backups,
identifiers and settings stay local/private. Historical COM assignments are
not a current port/family binding; preserve the separately coordinated owner
of every other device. This source-review plan grants no physical action.

## Completion and resume handoff

The review stage is complete when the source matrix, dependency map, per-file
reuse decision and first finite contract/test proposal are concrete. Record
what was task-owner reviewed versus independently reviewed. Shared-code edits
need their own contract review and meaningful ESP32/C3/S3 regressions.

Commit completed changes separately, inspect staged content and all newly
exposed Git history/refs before any authorized publication, and preserve
unrelated changes and private inputs. No main integration or installed-runtime
promotion follows from source review. The present checkpoint saves the plan
only; the later resumed continuation is recorded in the source matrix and roadmap.
