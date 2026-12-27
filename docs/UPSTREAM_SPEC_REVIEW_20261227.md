# Upstream contract review, 27 December 2026

Final scope: Espressif `093b0c343e5457f16ead57d89cf2a75361cf3acf`
combined with local implementation `675c876f85ba` and the source-bound
adaptations in `codex/upstream-20261120`.
The [final migration result](UPSTREAM_MIGRATION_RESULT_20261227.md) and
[canonical receipt](validation/upstream-final-20261227.json) state current
source/binary identities, collected tests and explicit limits. The
[111-commit review matrix](validation/upstream-commits-20261227.json) has a
recorded disposition for every commit. The
[35-file overlap ledger](validation/upstream-overlaps-20261227.json) retains
initial and final blob IDs and validation results; six final overlap blobs
are byte-identical to starting main.

The preparation/review notes below are retained as historical checkpoints.
Their then-current "unrun" and "pending" wording does not override the final
result. Initial negatives and diagnostic limitations remain preserved;
initial new-platform support is not full peripheral/silicon qualification.

## Official references

* [ESP32 TRM v5.9](https://documentation.espressif.com/esp32_technical_reference_manual_en.pdf),
  chapters 8, 10, 19 and 20.
* [ESP32-C3 TRM v1.4](https://documentation.espressif.com/esp32-c3_technical_reference_manual_en.pdf),
  chapters 1, 2, 8, 10, 11, 16, 26 and 27.
* [Versioned IDF UART guide](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32c3/api-reference/peripherals/uart.html),
  input flushing and FIFO/overflow events.
* [QEMU MTTCG design](https://www.qemu.org/docs/master/devel/multi-thread-tcg.html),
  Memory maps and TLBs / Emulated hardware state; compare the matching
  `docs/devel/multi-thread-tcg.rst` retained in the pinned source.
* [QEMU testing guide](https://www.qemu.org/docs/master/devel/testing/main.html),
  QTest and portable tests.

Public TRM versions above were checked on 27 December 2026. Register layouts
also have vendor headers in this source and in versioned IDF. A header's
address/mask alone is not evidence of a behavioral contract.

## Fix review and test oracles

| Change | Official contract / source assessment | Disposition and tests |
| --- | --- | --- |
| UART RXFIFO_RST `4dcc05c03e` | ESP32 19.3/CONF0 and C3 26.4.2 specify receive FIFO reset. C3 UART guide explains discarding buffered input. | Keep upstream ring representation and explicit reset, preserving local classic IRQ latches and fast RX. New `uart-test.c` checks discarded bytes and post-reset reception on classic/C3/S3. |
| UART overflow `31c98902dd` | TRM describes overflow interrupt; exact corrupted-byte ordering is not established by the cited prose. Upstream records empirical ring behavior. | Retain opt-in overflow with default off. Reject simultaneous fast-rx/overflow as incompatible line-time policies. Overflow flag, pacing and negative configuration controls remain required. |
| TIMG `94b0258d35`, `a7b46d7446`, `fa040a3daa` | C3 11.2.1 maps encoded 0/1 to divisors 65536/2; prescaler reset requires the counter disabled. 11.2.6 limits acknowledgement to interrupt state. 11.5 supplies reset bits. | Preserve local clock properties; remove local rate overwrite on acknowledgement. Extend `timg-test.c` to C3 and add count-preserving reset/acknowledgement checks. Long-run fractional-rate fidelity still needs review. |
| SYSTIMER `c2b0075550` | C3 10.4.2/table 10.4-2 requires target crossing or immediate delivery of a recently passed target. 10.4.3 distinguishes configuration from load synchronization. | Keep ceiling deadlines and periodic rearm. Remove the upstream 10-us firmware grace delay: no such interval is specified. New `systimer-test.c` tests 62/63-ns boundary and already-passed target. Period/load ordering remains to be checked. |
| C3 raw status `cbf704f7e9` | C3 chapter 8 separates peripheral source status from CPU enable/priority and pending state. | Preserve local EIP/priority implementation. New `c3-status-test.c` checks both source words, read-only behavior, deassertion and reset. |
| GDMA EOF/error/reset series | C3 2.4.5--2.4.7 and EOF-address registers describe completion identity, error interruption and channel reset. | Keep shared fixes and test the actual C3 register adapter. New `c3-gdma-test.c` checks multi-descriptor data/EOF, invalid source without destination corruption and cancelled pending start. Upstream S3 tests are retained separately. |
| Classic IRQ OR / status | ESP32 chapter 8 routing and status contract; local implementation already combines sources. | Use upstream bounded map access and output-level tracking, retain raw DPORT status. Existing status/clock-stall tests plus shared-line/edge controls must pass. |
| Generic TLB `1bfac25add` | QEMU MTTCG design requires safe ownership/synchronization for per-vCPU TLB modifications. | Upstream schedules the invalidation on its owner. No classic-cache causal claim. Threaded S3 reproducer / generic regression still required. |
| CPENABLE `b3b25021b1`, `82ff71181a` | The searched ESP32 TRM does not document CPENABLE reset. Official IDF Xtensa configuration confirms coprocessor support, not reset value. | Retain the upstream reset policy as empirical compatibility behavior. Test both cores/reset types; explicitly do not label `0xff` as independently proved by the public TRM. |
| C3 SPI mode/dummy / GD QE | TRM SPI phase controls and the selected flash manufacturer's mode/dummy/QE protocol must agree together. | Preserve classic local input-delay/byte-dummy convention. Combine C3 WB_MODE with upstream rounding; additional manufacturer/compensation tests and datasheet checks remain required. |
| C3 mstatus / new CPU CSRs | C3 register 1.5 and the chip-specific CPU chapters distinguish C3 standard masking from newer PLIC/CLIC. | Preserve local C3 arbitration/C2 PMP, retain newer CPU modes; guard ISA properties under TCG. ISA/masking/reset and new-machine initialization checks remain required. |
| BT clock registers | C3 chapter 16 contains clock-divider register definitions. No controller/radio behavior follows from readback. | Retain readback/masks/reset. Add mask/reset checks; no HCI/HID interoperability claim. |
| Windows build guards / slirp | QEMU build/test documentation and dependency APIs; local pinned slirp remains the selected Windows static dependency. | Keep local listener/backlog patches, integrate detection/guard improvements. Offline Windows candidates, network regressions and portable qtests remain required. |

## Conflict resolution ledger

The initial merge stopped in 18 files. Resolutions below are source changes
only and remain subject to build, regression and final source review.

* `hw/char/esp32_uart.c`, `include/hw/char/esp32_uart.h`: upstream RX ring,
  local FULL/TOUT latch rules, both runtime options and explicit exclusion.
* `hw/gpio/esp32_gpio.c`, `include/hw/gpio/esp32_gpio.h`: keep existing matrix
  and external-input paths; select upstream configurable-offset GPIO behavior
  for new-chip layouts. Keep one shared IO_MUX array. Avoid a 32-bit shift by
  high pin numbers in the new low-32-bit loopback path. This does not implement
  additional high GPIO banks.
* `hw/riscv/Kconfig`: retain C2 and all new upstream machines.
* `hw/ssi/esp32_spi.c`, `include/hw/ssi/esp32_spi.h`: retain local DMA,
  transfer completion, opcode selection and input-delay-aware dummy logic.
* `hw/ssi/esp32c3_spi.c`: keep local opcode/write handling; add upstream
  mode phase and dummy rounding.
* `hw/timer/esp_systimer.c`: configurable frequency with upward-rounded
  deadlines; documented immediate late alarm.
* `hw/timer/esp_timg.c`: merge upstream timer fixes and new-chip clock inputs
  with local APB/XTAL properties.
* `hw/xtensa/esp32.c`, `target/xtensa/op_helper.c`: preserve local cycle-mode
  rebase/compare paths; retain upstream normal-mode clock and reset fixes.
* `hw/xtensa/esp32_intc.c`, `include/hw/xtensa/esp32_intc.h`: use upstream
  bitmap/status/routing implementation and eliminate duplicate declarations.
* `include/hw/riscv/esp32c3_intmatrix.h`: add source-status offsets while
  preserving vendor-derived priority/EIP definitions.
* `target/riscv/cpu.c`: retain allocated FDT ISA-base formatting and upstream
  bounded XLEN value.
* `target/riscv/esp_cpu.c`, `target/riscv/esp_cpu.h`: keep C2 clock/PMP and C3
  cause-provider hooks, add upstream CLIC/CSR/64-bit IRQ-line handling and
  shared-TCG-table re-entry guard.

Auto-merged files also require review. In particular, C3's locally added ISA
properties needed an explicit TCG guard although Git reported no conflict.
New-machine support is initial upstream support, not complete validation of
each peripheral or undocumented silicon behavior.

## Supplemental documentation discrepancies

The C3 TRM v1.4 register 16.9 labels the fractional-divider bits reserved,
while the official
[IDF v6.1.1 header](https://github.com/espressif/esp-idf/blob/v6.1.1/components/soc/esp32c3/register/soc/system_reg.h)
defines the integer and fractional fields with reset annotations. The fetched
header SHA-256 is
`9514012b8317576fa16a5915d37419f6499f3be0de6e9c53a4ba01de26f3bbd7`.
Its masks/defaults agree with upstream. `c3-clock-test.c` uses those official
SDK definitions as its readback/reset oracle. Public TRM agreement alone is
not claimed for the omitted fields.

[GigaDevice GD25Q32C Rev4.1](https://download.gigadevice.com/Datasheet/DS-00088-GD25Q32C-Rev4.1.pdf),
section 7.11 and figure 13 on page 23, distinguishes mode byte and four
four-lane dummy clocks, with QE at S9. This supports the local three-byte
mode/dummy convention for that flash model and upstream's corrected fallback.
Compensating host-controller clocks still require controller-specific tests.

A longer TIMG prescaler test is added after the first candidate freeze: at
80 MHz / 65536, ten virtual seconds contain 12,207 whole ticks. It is
intended to expose residual integer-rate truncation in upstream's first fix.
It is unrun and no new timer correction is made from an assumed pass/fail.
The first build capsule at `44ca9a9975` remains immutable and does not contain
these later clock/long-rate tests.

Additional source-only cases check opt-in UART overflow without assuming the
post-overflow corrupted-byte sequence, and rearming periodic SYSTIMER after
an expired target. The common qtest header rejects disabled GLib checks;
required machine clock advancement executes before its assertion. These
later test changes are also unrun and outside Build01.

For the upstream functional SHA-224 state fix `07063f6b61`, official
[IDF v6.1.1 SHA HAL](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_hal_security/sha_hal.c)
uses eight state words; the
[C3 register helper](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_hal_security/esp32c3/include/hal/sha_ll.h)
defines text/digest transfer ordering. Their retrieved SHA-256 values are
`afdeb77844e9f314e5206a4504d87d9abcc2c418a26cc8d15497e2a4909b2812`
and `51c54a3e152859a07bc0595edbf5e6a7598ecd4a7cd162e3d52a84fbc28fa68e`.
New `c3-sha-test.c` interleaves two message contexts, saves/restores all eight
register words and checks the final seven-word digest against a known-answer
message independently checked with Python hashlib. A plain multi-block run
alone would not exercise context replacement. This checks functional
compatibility of the register save/restore interface.
The test remains unrun and is outside Build01.

New `c3-flash-test.c` covers single/fast/dual-output/quad-output/dual-I/O/
quad-I/O reads for both GD25Q and W25Q, including SR2.QE programming and
the explicit mode-byte phase. It uses disposable 4-MiB synthetic images
with distinct adjacent bytes. Winbond's original W25Q32JV RevI (2021)
datasheet, pages 27--32, is available through this
[vendor-authored PDF mirror](https://devzone.nordicsemi.com/cfs-file/__key/communityserver-discussions-components-files/4/W25Q32JV-RevI-05042021-Plus.pdf).
Its quad-I/O phase agrees with GigaDevice's four-clock/two-byte dummy phase.
The official
[IDF v6.1.1 SPI HAL](https://github.com/espressif/esp-idf/blob/v6.1.1/components/esp_hal_mspi/spi_flash_hal.c),
`get_dummy_n`, derives extra controller clocks from input delay; retrieved
SHA-256 `8d50dbbc8dc4d251f1b75f97608890ef95da08b06a68fb4a27a1e6a2a35941a7`.
The test also checks the retained SSI byte-alignment convention with one
compensation clock. It does not claim analog sampling fidelity or complete
continuous-read/wrap support. These tests are unrun and outside Build01.

New `tools/test_esp32_cpenable_reset.py` generates minimal LX6 reset stubs
for both classic cores. Each records CPENABLE, writes it to zero and records
that write. The controller checks power-on, each RTC CPU-only reset and QMP
system reset, with peer-mailbox isolation and natural QMP quit. The policy
oracle is the upstream silicon observation, with the public-documentation
limitation above. No emulator execution has yet qualified this test.

C3 TRM v1.4 register 1.5 also specifies that only the low MPP bit is
writable and the high bit follows it. Upstream's new write mask restricts
reserved bits but still delegates MPP legalization to the generic core.
New `tools/test_esp32c3_mstatus.py` tests all-ones/zero and each individual
MPP bit, twice across system reset, using a synthetic RV32 ELF and natural
HMP quit. This is a pending check of an apparent incomplete upstream fix;
no runtime failure or corrective emulator change is asserted yet. This
controller was added after Build02's source freeze and is independently
versioned; the frozen emulator inputs remain unchanged.

The ESP runner's machine inventory also uses a successful `query-machines`
probe from `libqtest`. Its old cleanup force-terminated that probe on Windows.
The inventory now sends QMP quit and collects its exit before freeing state,
as the ESP cases already do. This test-driver-only change is outside frozen
Build03 and requires a separately identified driver rebuild before claiming
natural shutdown of both inventory and test VMs.

## Collected TIMG negative and corrective candidate

Build04 failed both S3/C3 long-interval divider tests: 10 virtual seconds
at APB / 65536 produced 12200 ticks instead of floor(800000000 / 65536)
= 12207. C3 TRM v1.4 section 11.2.1 specifies an integer prescaler, not an
integer-Hz output clock. The corrective source retains source Hz/divider and
a stable epoch, with rounded-up alarm deadlines and saturation for distant
wraparound alarms. It also accounts for the old direction before changing
configuration. Added checks read APB / 3 every 10 ns and test the first alarm
at 37/38 ns. This candidate has not yet been compiled or run; the original
negative evidence remains unchanged in Smoke03/04. Classic ESP32 uses its
separate timer implementation.

## Collected C3 MPP negative and corrective candidate

Smoke04's synthetic RV32 guest read MPP=0 after writing bit 11 alone,
in both power-on and system-reset phases; TRM v1.4 register 1.5 requires
MPP=3. The reserved-bit mask was already correct, but generic legalization
rejected MPP=1 before the C3 rule could apply. A C3-only per-CPU flag now
mirrors bit 11 into bit 12 before generic WARL legalization. Other RISC-V
models retain their existing rules. The existing guest tests all-ones, zero
and each individual MPP bit across reset; candidate runtime validation is
pending.

## New-platform review boundaries

Checks09 confirms a Windows LLP64 portability defect in C5/C61/H4 CLIC:
enabling line 33 also reads as enabling untouched line 1. All three fail
the same independent-line test; P4, already using `BIT_ULL`, passes it.
The official [IDF v6.1.1 C5 CLIC header](https://github.com/espressif/esp-idf/blob/v6.1.1/components/soc/esp32c5/include/soc/clic_reg.h)
defines indexed word/byte controls at four-byte strides, with independent
IE bits (lines 74, 105--110 and 129--135); retrieved SHA-256
`f91719a3abd9524fb34378583fbc36716a1ab99ed055189caa21a948b14fe007`.
The shared official CLIC LL header specifies 48 lines. Upstream's storage
is 64-bit, but `BIT(line)` uses 32-bit `unsigned long` on Windows. Correct
only these three adapters to `BIT_ULL` for their line masks, matching P4
and the shared ESP CPU. The regression covers lines 33/40/44/47 and their
low partners, both enable directions and byte IE/ATTR writes. Corrective
build/replay is pending; preserve the first negative (natural QMP exit
zero for every model and all 519 input pins unchanged). Classic/C3 models
are unaffected by this source correction.

Core07's two SPI input-delay controllers stopped before launching QEMU:
their exact helper hash still preceded local `acee70fb2b`. The complete
helper diff only adds `close(expected_exit=False)` and suppresses the old
early-exit error for an explicitly expected exit zero; all 274 MMIO oracles
are unchanged. Refresh the single reviewed helper pin to `e38a61d7a96f`.
This does not relax the hash check or change emulator behavior. Replay is
pending. IO07's legacy payload-only DAC mode is outside the current contract
documented in `ESP32_DAC_FIFO_TIMING.md`; explicit timeline mode passes all
six cases. Audio model/helper blobs are byte-identical to starting main,
and PCM, FIFO/held-output and reset suites also pass. Retain the legacy
negative for old-binary comparison rather than altering the DAC contract.

The finite local generic-TLB regression is
`tools/test_esp32s3_iommu_mttcg.py`: synthetic LX7-compatible ROM, two distinct
TCG vCPU threads continuously reading the S3 flash mapping, 64 page switches
and separate progress/data mailboxes. It requires both cores eventually to
observe every selected page and collects QMP quit. This exercises the IOMMU
notifier path without the original external-firmware workload; it is not a
proof against every race. This newly prepared controller is unrun, and does
not change frozen Build07 emulator source.

Final11's other 45 commands pass, including all corrective CLIC and C2/C3
checks, but the original S3 debug-injection variant observes one core's old
flash page after a host QTest MMIO write while both cores run. Both cores
continue making progress and QMP quit exits zero. Preserve that diagnostic;
it is not yet evidence that firmware MMIO has the same fault. The revised
S3 fixture makes core 0 perform the MMIO write and only requests the page
through ordinary shared DRAM, matching the upstream firmware reproducer.
The unchanged observation/progress assertions still require both cores to
see all 64 pages. Explicit `--mmu-writer=qtest` retains the earlier diagnostic
mode. Guest-writer replay is pending; no generic TLB model change follows
from the debug-only observation. IOMMU12's guest-writer case passes all 64
switches, natural QMP exit zero and unchanged pins. One predefined 1024-switch
guest case remains to check the scheduling concern raised by the diagnostic;
the optional test bound is explicit and cannot expand beyond 1024.

Official public manuals checked during review include
[C6 v1.2](https://documentation.espressif.com/esp32-c6_technical_reference_manual_en.pdf#page=1),
[H2 v1.2](https://documentation.espressif.com/esp32-h2_technical_reference_manual_en.pdf#page=1),
[C5 v1.1](https://documentation.espressif.com/esp32-c5_technical_reference_manual_en.pdf#page=1)
and [C61 v1.0](https://documentation.espressif.com/esp32-c61_technical_reference_manual_en.pdf#page=1).
C6 table 5.3-1 maps HP SRAM at `0x40800000`; this supports the chip-specific
GDMA descriptor-base correction `337e362072`. C5 register 2.66 describes
SHV-selectable indirect vectoring and byte-wide CLIC attributes, matching
the intent of `73015dceb5`. C61 register 8.38 identifies offset `0xb0` as
ECC power control, supporting removal of the unrelated random-value stub
in `524198124c`; its complete reset bits are not qualified by that deletion.

The added PMA and upper-PMP CSRs have storage-only paths, not full access
enforcement. Hardware-loop/PIE/DSP state readback does not implement those
instruction sets. New-platform clocks/analog-ready/reset and ROM patches
include compatibility approximations. In particular S3's cross-core reset
20-ms hold is an explicit scheduling approximation, not a TRM-derived reset
latency. Preserve these distinctions in final reporting. Generic MTTCG
validation must not rely on the upstream issue's external-device firmware
or its fourteen concurrent boots; the local validation owner permits one
VM at a time. The original issue is diagnosis evidence, not our test result.
