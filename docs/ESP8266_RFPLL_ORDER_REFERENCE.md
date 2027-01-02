# ESP8266 RFPLL-named control/status order reference

Status on 2 January 2027: the passive observer, native controls and diagnostic
SDK image are built and checked. The single physical transaction completed,
and the full original Flash was restored and verified by readback. Independent
final-image/protocol review and software/typed-closure collection pass.
No register7 implementation or new QEMU station/network acceptance is claimed.
The [software validation record](validation/esp8266-rfpll-order-observer.json)
binds actual products, source bodies and completed checks to that limited scope.

The [preceding restored reference](ESP8266_RFPLL_STATUS_REFERENCE.md) observed
changes in returned values and in the SDK's bit7 polling predicate, but did
not establish their initiating operation. Its old per-key journal omitted
host0/block `0x63`/register1, and its detailed status-change prefix truncated.
The new observer addresses that specific coverage gap without requesting any
additional internal-I2C operation.

## Exact SDK evidence and cross-chip limit

The actual ordinary SDK ELF's `ram_restart_cal` is a 105-byte, straight-line
function at `0x40257354`. All 44 instructions and its consumed literal join
the actual bytes. Its four call0 calls through SDK PHY table offset156 have
these six arguments: block, host, register, high bit, low bit, value.

| Order | Block | Host | Register | High/low bit | Value |
| --- | --- | --- | --- | --- | --- |
| 1 | `0x62` | 1 | 0 | 6/6 | 1 |
| 2 | `0x62` | 1 | 0 | 5/5 | 0 |
| 3 | `0x62` | 1 | 0 | 5/5 | 1 |
| 4 | `0x62` | 1 | 0 | 6/6 | 0 |

The analysis invalidates caller-saved registers after each call. It keeps the
SDK's `g_phyFuns` pointer distinct from the mask-ROM global. The complete table
join identifies offset156 as the original SDK write-mask helper and offset216
as `ram_restart_cal`. This proves the software sequence, not a physical
calibration trigger or a reset specification.

The retained mask-ROM `rom_restart_cal` at `0x4000781c` has a separately
byte-joined 75-byte/29-instruction body. Through the ROM's own PHY pointer at
`0x3fffc730`, offset152, it writes the whole register0 bytes `0x5f`, `0x7f`,
`0x3f` to block `0x62`/host1. Their bits6/5 have the final three settings of
the SDK sequence, but the other bits are overwritten rather than preserved.
The [annotated ROM listing](rom/esp8266-rom.annotated.txt) now explains these
calls. This source result does not resolve the runtime callback or prove a
hardware trigger, and no ROM execution is credited by the static join.

The ESP8266 `wait_rfpll_cal_end` consumes bit7 of host1/block `0x62`/register7.
The independently published [ESP32-S3 reconstruction](https://docs.jupiter.au/esp32-open-mac/phy-hal/rfpll-calibration-and-btbb/)
describes a similar register0 bits6/5 sequence but polls register7 bit1. That
is a useful comparison lead, not an interchangeable ESP8266 register contract.
ESP8266 SDK/ROM bytes and appropriately scoped board observations retain
priority.

## Passive journal contract

The separate `rfpll_order_trace.h` reducer receives only successful returns
from the existing SDK wrappers, under their short observer lock. It selects
all wrapped writes to block `0x62`/host1 or block `0x63`/host0 and reads of
block `0x62`/host1/register7. Write entries contain requested bytes; read
entries contain returned bytes. A write does not manufacture a readback.

The journal retains at most 128 events. Every selected write and the first
following status read are retained, even if that read repeats the previous
value. Other unchanged reads in the same phase are compressed into counters.
Value/phase changes remain events; full operation/read/write/repeat counters
continue after the event cap, with explicit drop/invalid-phase/saturation
fields. Required checks use ordinary code and remain enabled under optimization.

This is **post-return software journal order**. Interrupt preemption can
separate a bus operation from its record; an added write-side cycle read/lock
also perturbs unselected writes. Wrapping CCOUNT values are not a physical
time measurement. The journal alone does not prove atomic bus ordering,
causality, latency, a reset default, PLL lock or analog calibration.

The original I2C and status frames remain intact. The new ORDER frame follows
both. The composed reader joins their complete read counts, checks footer
ordering and records whether the retained initialization prefix includes a
register0 control write followed by a status read. The physical collection
requires that coverage, with no particular returned byte or success-bit state.
Mocked controls explicitly accept a zero polling predicate.

## Completed software checks

- Sixteen new decoder controls pass ordinary and optimized Python. Twenty-three
  actual-source mocked lifecycle/collection controls pass in both modes, with
  no port access, including primary failures, full restore and conditional
  restore-only recovery.
- The actual portable C reducer passes its ten-call test runner at O0 and O2.
  The unchanged native worker's checked process returns establish those cases;
  its build log contains stage markers rather than captured C PASS output.
- All seven SDK compile/archive/link/package/compose stages complete naturally,
  with unchanged inputs and no timeout/forced cleanup. Independent compiler
  collection confirms the actual products. The real firmware configuration,
  main/API calls and image composer retain the prior contract.
- Owner final-image checks join all 70 table fields, only the two selected
  wrapper slots, and six original SDK bodies: raw read/write, both mask helpers,
  polling and `ram_restart_cal`. All 729 reachable observer instructions,
  opcode widths/bytes, 77 literal operations and return call paths pass.
- Both direct wrapper frames remain 48 bytes; begin/end remain leaf helpers.
  The new fixed state is 3116 bytes and selected observer globals total 10182
  bytes in DRAM. This does not establish the complete SDK/interrupt stack or
  runtime heap budget. The exact 2 MiB image, including every unassigned erased
  byte, is checked.

Two owner-reader setup negatives remain preserved locally: an inherited
own-path equality assumption and an inherited stack-sidecar basename. Focused
saved-data readers correct those assumptions without changing source/products
or replaying target work. Independent final-image/protocol review checks the
actual compiled image separately from compilation.

## Collected reference and next model decision

The single sole-ESP8266 family retained the qualified complete fresh preimage,
program/readback/untouched-upper-span checks, bounded observation, durable
restore journal and full original Flash restore/checksum/readback/status.
Recovery is conditional on actual primary Job zero; a primary negative remains
negative even after restoration. Normal boot is only a request unless observed.
The actual worker completed successfully, with no timeout, forced cleanup,
recovery or input drift. It verified full restoration and serial/Job closure.
The outer tool handle later became unavailable, so an outer launcher exit code
is not claimed. A separate successful OS query found no remaining owned family
process; the first sandbox-denied query was not used as evidence of zero.
Normal boot of the restored firmware was requested, not separately observed.

The complete typed frames join their selected read counts. Within the retained
prefix, an SDK-compatible four-write shape is followed immediately by status
reads, including an observed false-to-true SDK polling predicate in a closed
read segment. The detailed order prefix is truncated, while aggregate counters
continue. This is a software-journal association, without exact function
attribution, atomic bus order, a controlled causality experiment or a latency
measurement. The raw sequence assessment remains local; independent collection
checks software and typed restoration/closure without reinterpreting it.

The next step is a separately opt-in functional model of the common control
sequence and polling bit, with explicit unmeasured inputs and virtual delay.
It must not turn a captured byte into a fixed success constant. A later model must
separate measured relationships from explicit software assumptions and preserve
default rejection, unrelated models and existing Hello restart/timing gates.
Raw observations, counts, UART, preimages and device/recovery fingerprints stay
local. The current QEMU still rejects register7; the full station/network and
actual yoRadio objective remains active.
