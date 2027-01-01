# ESP8266 host0 RFPLL-named reset sequence

Status on 1 January 2027: the explicit hardware-model subset is compiled and
collected. All 93 C cases and 27 compatibility controllers pass, including a
component executing the unchanged mask-ROM reset body. Stock Hello World
retains its complete eleven-delay +/-2% cycle and normal ROM restart.
With the new option off, the [preceding station boundary](ESP8266_RF_CHANNEL_CONTROL.md)
remains unchanged. Enabling it passes that command and reaches a different
internal-I2C read command described below. Station/network initialization is
still incomplete. See the [sanitized result](validation/esp8266-rfpll-reset-sequence.json).

The primary path remains hardware/register emulation. The
[ROM/SDK-interception experiment](ESP8266_WIFI_HLE.md) is separate and has no
applied CPU patch or runtime acceptance. Original application firmware must
remain unchanged for QEMU.

## What the software establishes

The retained mask-ROM `rom_rfpll_reset` at `0x40007868` and the actual ordinary
SDK's IRAM implementation at `0x401048c4` issue the following ordered byte writes
through their respective PHY write-callback slot at offset 152:

| Order | Internal block | ROM host ID | Byte register | Written software constant |
| --- | --- | --- | --- | --- |
| 1 | `0x62` | 1 | 10 | `0xa6` |
| 2 | `0x62` | 1 | 10 | `0xa7` |
| 3 | `0x62` | 1 | 10 | `0xa5` |
| 4 | `0x63` | 0 | 1 | `0xf3` |
| 5 | `0x62` | 1 | 11 | `0xc0` |

The SDK fourth call is at `0x40104913`; its return site is `0x40104916`.
File-only inspection joins every instruction byte in both complete bodies to
the retained SDK ELF and mask ROM, the consumed pointer literals and the SDK's
actual write-callback table cell. No guest or board was run by that inspection.
These bodies use `call0`: A2/A3/A4/A5 supply block/host/register/value.
The ROM global at `0x3fffc730` and the SDK's separate PHY-table global must not
be treated as interchangeable pointers. An indirect call's actual target
depends on the installed table.

The [retained ROM listing](rom/esp8266-rom.annotated.txt) contains the original
instructions. The [public ROM linker map](https://github.com/esp8266/Arduino/blob/master/tools/sdk/ld/eagle.rom.addr.v6.ld)
also identifies `rom_rfpll_reset` at `0x40007868`; it does not define analog
register bits, reset values or physical consequences.

The existing [ESP32 PRO listing](rom/esp32-pro-rom.annotated.txt) contains a
corroborating block `0x63`/host0/register1 write of `0xf3` in its function at
`0x40004680`. That implementation uses a windowed `callx8` ABI and callback
offset 160, and its surrounding register sequence differs. This is a useful
software comparison, not proof of equivalent peripherals or a reason to copy
the rest of the ESP32 behavior into ESP8266.

## Device contract and limits

The independent `esp8266.sar` property `rf-i2c-pll-reset-approx` defaults false.
It also requires the existing clock, host1 and channel approximations. It admits
only the fourth write above; other bytes and a logical internal-I2C read of
that register remain unsupported. Reading the command port after completion
shows its retained transport command, not an independently measured analog
readback of register 1.

The command reuses host0's existing busy ownership, timer and separate block
`0x63` storage. It cannot replace a pending legacy block `0x77` command, nor can
a new legacy command replace it while busy. Host1 retains its separate timer.
No alias between host0/block `0x63`/register1 and host1/block `0x62`/register1
is introduced.

**Our approximation:** store the opaque written byte and complete the existing
bus transfer after 1000 virtual ns. Existing device reset cancels pending work
and clears the software backing. No physical reset/readback/latency is claimed.
The function name does not establish which bits reset a PLL or their active
levels. The candidate does not clear other RF/SDM fields, manufacture lock or
calibration data, assert readiness, change clocks/IRQs or reset the CPU.

Source inspection preserves all previous 90 C bodies and registration order.
Three new cases pass: sixteen
option combinations; exact byte/busy/bank/width/read-command rejection and
nonmutation; immutable startup property and reset cancellation.
Four new mocked observer controls pass in ordinary and optimized Python.
The initial broad test harness found four strict source-authority failures;
after the exact current LF-source binding update, all 83 affected observer
controls pass in both modes. The separate real-ROM fixture has five pure
controls passing in both modes, including byte-identical ROM embedding and
preparation without a guest. The earlier harness/source-binding negatives are
retained. Pure source controls remain separate from actual guest evidence.

## Collected functional evidence

The three-TU/two-link compiler completed all five stages. Its actual products
pass the 27-row compatibility graph, including ESP32/C3/S3 checks and the
existing RGB/GDMA units. Seven companion products are retained from the full
build; the RISC-V executable was not rebuilt for this private SAR change.
All 93 C cases pass without skips.

The new component calls the unchanged mask-ROM function through a
fixture-supplied callback table and two synthetic bank seeds. Over two passes
it observes two reset-body entries, fourteen I2C-write entries and eight
I2C-read entries. Each pass has eleven bus completions, six on host1, and
preserves the selected SDM and legacy-bank fields. A host reset is used between
component passes; it is not evidence of the application's restart.

The separate unchanged SDK Hello World executes its own complete restart:
eleven virtual UART-LF delays lie between 999600.170 and 1000228.245 us,
maximum absolute error 0.039983%, with two ordered ROM entries and two
greetings. No host reset is used for that proof. These are deterministic
virtual-time results, not wall-clock or silicon timing measurements.

Both station diagnostics close naturally with QMP quit, actual stdout EOF,
zero controller errors and only the private flash copy's NVS sector changed.
With this option off, the first panic retains the rejected host0/block
`0x63`/register1 write at `0x4010481a`. With it on, the exact completion event
follows the earlier channel-control field RMW. The next first-panic instruction
is `s32i a13, a15, 0` at `0x4010472d`, byte-joined to the ordinary SDK ELF:
it writes the **read command** `0x762` to `0x60000d04`, selecting
host1/block `0x62`/register 7 in `rom_i2c_readReg`. This is an MMIO write
initiating an internal-bus read, not an MMIO read. The generic invalid-access
key is absent in both reports; the tuple comes from the first printed panic
frame and instruction, not a fabricated generic event.

The asynchronous completion log and a later stopped counter are different
observation phases. A never-run first enabled packet was replaced before
execution to record relative event order without requiring a host0 timer to
complete before an unrelated host's first error. No model, clock, timing
tolerance or guest argument changed. The replacement's eleven pure controls
pass in ordinary and optimized Python; the original packet stays withdrawn.

The source/recipe and actual compiler output have independent positive
collections. An independent retrospective source/product/route review and
saved-data collection also confirm all four actual runtime families, without
replay or backdated launch approval. The next tuple's opcode/operand join above
is a separate task-owner file-only assessment. No installed runtime, CPU
interception hook or physical board was changed by these tests.

## Physical reference and next execution gates

The previous passive running-SDK trace covered host0 registers 0/3/4/5 and
host1 registers 0/1/4/5/7/10/11. It did not record host0/register1. No physical
word or reset reaction is inferred from that trace or imported into the model.

Where a fresh board reference is feasible, extend the passive diagnostic's
fixed target list to this tuple, forwarding the actual SDK call without
adding analog operations. A diagnostic observer is separate from adapting
production firmware for QEMU. Before any board use, join the actual final
ELF callback table, code/literals/ABI and bounded RAM records; preserve the
entire board preimage, use the freshly identified ESP8266 port, and restore
and verify the complete original firmware after the finite transaction.
Raw captures, identities, backup contents and recovery fingerprints stay local.
Such an observation can prove a call/return sequence; it cannot by itself
establish analog bit semantics, readback, RF effects or calibration timing.

Next, establish the host1/block `0x62`/register7 read contract from ESP8266
documentation, actual SDK/ROM callers and a bounded physical reference where
feasible. The earlier passive trace's coverage of that tuple does not by itself
establish readback/reset/calibration semantics or justify a fabricated success
value. Station initialization, MAC/DMA, association, DHCP, data exchange and
actual yoRadio remain incomplete.
