# ESP8266 internal-I2C RFPLL-named status investigation

Status on 1 January 2027: passive observer compiled and checked; the single
physical reference completed and the original full Flash image was restored
and verified by readback. No new register implementation or calibration
semantics are qualified by this document. The
[preceding collected model](ESP8266_RFPLL_RESET_SEQUENCE.md) remains unchanged.
The active goal still includes real station initialization/network exchange
and the actual ESP8266 yoRadio firmware.
The [validation record](validation/esp8266-rfpll-status-observer.json)
separates native/SDK checks, the collected physical reference and remaining
model gates.

## Actual software boundary

The unchanged ordinary SDK first faults at `0x4010472d`, instruction
`s32i a13, a15, 0`: a 32-bit MMIO write to `0x60000d04` supplies command
`0x762`, initiating an internal-bus **read** of host1/block `0x62`/register7.
Its generic invalid-access report field is absent; the tuple is joined from
the first printed panic operands and the actual ELF instruction/literal.

The actual SDK symbol `wait_rfpll_cal_end` occupies 76 bytes at
`0x402573c4..0x4025740f`. It delays 20 us, then calls its PHY table's
read-mask slot at offset 148 with block `0x62`, host1, register7 and both mask
indices equal to 7. A nonzero return exits the loop. A zero return repeats,
at most 100 times, and the final zero iteration emits a diagnostic. This
establishes the software polling predicate and retry policy. It does not
specify a hardware-ready bit, a calibration trigger, lower-bit meaning,
reset value or analog latency. The SDK PHY pointer remains distinct from
the mask-ROM global.

The [ESP8266 reverse-engineering memory map](https://github.com/pfalcon/esp8266-re-wiki-mirror/blob/master/Memory_Map.mw)
corroborates the transport's block/register/data packing and busy bit25; it
does not define this host1 register's fields. Espressif's
[ESP8266 resources FAQ](https://www.espressif.com/en/products/socs/esp8266ex/resources)
notes that some internal ADC/RF register information is unavailable for public
use. That related limitation is not a specification for this RFPLL tuple.
ESP8266-specific evidence keeps priority over similarities in ESP32 models.

## What the saved board reference can prove

The already restored [running-SDK reference](ESP8266_I2C_REFERENCE.md) contains
eight retained reads and no retained writes of this tuple, all during the
initialization phase. The returned byte is unchanged within that prefix, but
the first-eight quota truncates the observation. It does not show every poll,
a transition, a reset default or completion latency. The raw values and all
device/recovery fingerprints remain private and are not model constants.

## Passive observation extension

The existing optional diagnostic continues forwarding the real SDK reads and
writes with the same call0 ABI and locking. The new reducer records only
successful returned reads of this tuple; it requests no extra I2C operation.
The original I2C frame and per-key quotas remain intact.

While enabled, the separate status frame keeps full saturating read/predicate counts and
first/last returned bytes for each of eight application phases. It retains up
to 64 value-or-phase changes, explicitly counts dropped changes, and keeps
the aggregate counters after that bound. Saturation and invalid phases are
explicit errors for a complete decoded reference. The additional reducer
state has a 1312-byte C layout, checked in both native controls and the actual
target ELF. Selected observer globals occupy 7066 bytes in DRAM; this figure
does not describe all firmware allocation or runtime heap headroom.

The journal is updated after the real SDK call returns. Interrupt preemption
can delay recording, so this order is not a complete hardware access order.
CCOUNT samples wrap, instrumentation perturbs timing, and neither establishes
CPU frequency or an analog completion time. UART emission stays after normal
Wi-Fi stop/deinit. The decoder requires a complete typed status frame and
checks phase totals against change runs when that prefix is complete.

Thirteen synthetic decoder controls pass ordinary and optimized Python; the
nine original I2C decoder controls also pass. Both O0/O2 native processes
complete the exact seven-call C test runner with checked successful exits.
The native worker records stage markers, not captured C PASS text; that output
authority remains explicit. Independent collection confirms those results.
A constructor-only native-map schema negative is preserved; it never created
a manifest or started a compiler. Sixteen mocked transport/collection/full-
restore controls pass in ordinary and optimized Python without port access.

The actual seven-stage SDK compile/archive/link/package/compose family closes
successfully and has an independent compiler collection. Final ELF inspection
joins all seventy PHY table fields, with only the two selected wrappers, and
the original read/write/read-mask/polling functions' instructions, branches,
calls and consumed literals. Direct callback frames are balanced and bounded;
the read wrapper adds sixteen bytes per invocation relative to its predecessor.
A complete SDK/interrupt/dynamic stack budget is not established by that local
frame proof.

The first linear callback reader reports an apparent out-of-IRAM literal.
A distinct reachable-byte assessment preserves that negative and proves the
suspected instruction at `0x401011ae` is an alignment decode artifact: the
actual incoming branch enters `0x401011ac`, after an unreachable byte at
`0x401011ab`. The corrected reader uses the retained LX106 opcode-length
table, both conditional successors and jump/return blocks, then checks every
reachable opcode byte, literal and return call path. Eight synthetic controls
pass ordinary/optimized Python. No address-range skipping, image change,
rebuild or physical replay was used to make the reader pass.

## Collected extended reference

The reviewed single physical transaction completed naturally. It captured a
fresh complete 4 MiB preimage before writing the diagnostic image, collected
the required normal SDK API checkpoints and complete typed observation frame,
then restored all 4 MiB and verified the original checksum, full readback and
persistent Flash status. The serial port and owned processes closed, with no
timeout, forced cleanup, recovery or software-input drift. Independent
software/typed-closure collection confirms those gates. It does not separately
interpret the private physical observations.

The extended observation contains returned-value changes and changes in the
SDK's bit7 predicate. Its 64-change prefix is truncated; the complete phase
counters continue beyond that prefix. This closes the previous first-eight
coverage gap for aggregate counts, while preserving the bound on detailed
event reconstruction. A constant returned value would not reproduce this
observed sequence. The capture still does not establish which operation
causes a transition, a reset default, analog completion latency or a calibrated
RF state. Raw values, counters, UART, preimage and device/recovery fingerprints
remain local.

The current QEMU model still rejects the host1/block `0x62`/register7 read
before a returned byte is available. Its preceding exact SDK instruction and
tuple proof remains the comparison boundary. No QEMU run of the newly
instrumented image is credited by this physical result. The completed physical
API checkpoints do not qualify QEMU station initialization or network exchange.
Normal boot of the restored firmware was requested; its application boot was
not separately observed.

## Completed checks and remaining gates

1. **Completed:** native reducer controls and the exact seven-stage offline SDK
   build with only the declared observer TU/header change; both independently
   collected.
2. **Completed and independently reviewed:** actual final
   ELF callback fields, real SDK callee instructions and
   literals, direct forwarding calls, IRAM code/literal residency, DRAM storage
   and composed image layout.
3. **Completed:** one freshly family-bound sole-port physical transaction with
   the existing complete preimage, exact program/readback/upper-span checks,
   bounded capture, durable restore journal and full original-image restoration.
   Existing programming/recovery bodies remain unchanged; capture waits for
   the later status frame and requires nonempty initialization-phase evidence.
4. **Completed:** coordinated exact approval, actual natural closure and full
   restoration, followed by local saved-data and independent typed-closure
   collection. The finite resource reservation was released after collection.
5. **Open:** join the observed predicate changes to candidate SDK/ROM initiating
   operations before implementing a status transition. Any
   subsequent model must identify its measured evidence and remaining
   assumptions; neither a fixed success value nor an ESP32 register analogy
   alone establishes the requested ESP8266 behavior.

The physical reference used the actual new 2 MiB diagnostic image and restored
the original full Flash afterward. Production firmware was not adapted for
QEMU, and no QEMU runtime replacement or new QEMU station/network acceptance
is claimed in this stage.
