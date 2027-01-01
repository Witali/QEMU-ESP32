# ESP8266 internal-I2C host 1 control-byte subset

The later [digital-RX successor](ESP8266_DIG_RX_CONTROL.md) passes the
following read and reaches host1/block62/register1. Its counter-phase
negative, event evidence and actual new products remain separate from the
original qualification below; the four-byte bank is not silently expanded.

This successor is collected after the
[synthetic PBUS transfer checkpoint](ESP8266_PBUS_TRANSFER.md). It advances
the actual official station path; it is not a physical RF/PLL model or a
network frontend. Existing ROM hosts 0/2/4 keep their earlier contracts.

## Source authority

The original mask ROM computes the command address as `0x60000d00 + 4*host_id`.
The retained official SDK's RAM wrappers independently compute the same
address, truncate the four arguments to bytes, pack block/register/data in
bits7:0/15:8/23:16, set write bit24 and poll busy bit25. The SDK read wrapper
returns the low byte of the completed data field. These facts establish a
software command interface, not analog register meanings or reset values.

The actual first station panic stops at SDK `rom_i2c_writeReg`, PC
`0x4010481a`. Its first-panic A15 and exact store instruction identify
`0x60000d04`; the generic invalid-access field and EXCVADDR observation are
absent. The caller `chip_v6_rf_init`, `0x40257d71..0x40257d7d`, supplies block
`0x62`, host 1, register 0 and byte 40. That byte is a static SDK instruction
constant, not a published physical capture.

`rf_i2c_init` also writes this host/block's registers 4 and 11; SDK
`rom_rfpll_reset` writes registers 10 and 11. Those later tuples are static
source evidence until actually executed. Conversely, the SDK function named
`rom_write_rfpll_sdm` targets block `0x63`, host 0; its name does not justify
adding registers 1..3 to the block-`0x62` bank. No external implementation is
copied, and ESP32 names/defaults do not override this ESP8266 evidence.

The following reconstruction describes the checked **software accesses**, not
original vendor C or a hardware specification:

```c
/* SDK arguments are truncated to bytes before this command is assembled.
 * Host ID 1 selects 0x60000d04. Bits24/25 are protocol write/busy fields;
 * their existence does not identify the meaning of a byte inside block62. */
address = UINT32_C(0x60000d00) + 4 * host_id;
command = block | (reg << 8) | (data << 16) | UINT32_C(0x01000000);
write32(address, command);
while (read32(address) & UINT32_C(0x02000000)) {
    /* The actual hardware latency is not established by this polling loop. */
}
```

SDK `rom_rfpll_reset` writes register 10 on host1/block62 three times with
`0xa6`, `0xa7`, `0xa5`, then writes register 11 with `0xc0`. The first two
values differ in bit0; the last two differ in bit1. This is a useful controlled
sequence to compare later, but neither the function name nor those changes
prove which physical reset, enable or calibration state each bit controls.
The present model stores the completed bytes; it does not interpret those
bits as a CPU reset or a PLL-lock event.

## Explicit approximation and isolation

The independent `esp8266.sar` property `rf-i2c-host1-approx` defaults off.
Both it and existing `clock-approx` must be selected for host 1 accesses;
selecting either alone never enables the other. The existing three-element
host array still represents ROM IDs 0/2/4. A separately appended host1 state
and timer avoid aliasing host 1 onto the old array slot for ROM host 2.

Only block `0x62`, registers 0/4/10/11 and aligned 32-bit commands are admitted.
Unknown hosts/blocks/registers, reserved command bits, guest busy-bit writes
and read commands carrying data fail without mutation. QTest replies discard
MemTxResult: its tests prove survival/nonmutation; source and dispatch joins
establish the configured transaction error, not guest exception delivery.

The byte register file, zero initial/reset values, independent host timer,
1000-virtual-ns completion, busy rejection and reset cancellation are **our
software approximation**, consistent with the earlier internal-I2C policy.
A write changes storage only when the transfer completes; reads sample that
storage on completion. No PLL lock, ready/calibration output, CPU or peripheral
frequency, IRQ, power transition or RF signal is synthesized.

`model-host1-completions` is an unconditional read-only QOM model diagnostic,
not MMIO or a physical counter. It counts actual completed host1 commands,
saturates at UINT32_MAX and resets to zero. An enabled station trace reads it
only after stopping the guest, without altering guest state or firmware.

## Collected qualification

Three new C methods cover both-option gating, every admitted field, exact
busy deadline, nonreplacement, byte readback/masked RMW, malformed/partial
accesses, host/block isolation, independent pending transfers, reset
cancellation and preservation of clock/reset state. All 78 previous methods
remain selected, and all **81 C cases pass without skips**. Thirty-nine pure
station controls pass ordinary and optimized Python.

The actual SAR/board/qtest compile producers and complete ordered links retain
the qualified PBUS/RTC objects. The composed compatibility proof passes all
eighteen preceding controllers, the retained real-ROM component and five
expected startup rejections: the reused classic outer exit-zero row plus
eighteen continuation exit-zero rows and five required exit-one rows.
The unchanged Hello World completes eleven +/-2% virtual delays and normal
ROM restart, with two ordered ROM entries and two greetings. Delay range is
999,600.170..1,000,228.245 us; maximum absolute error is 0.039983%. Host-wall
or physical-clock accuracy is not inferred.

With earlier profiles retained and host1 disabled, station preserves panic
PC `0x4010481a`; its generic invalid-access field is absent. With the new
option explicitly enabled, the post-stop model counter is exactly one and
the corresponding initial SDK command actually completes. The next first
panic is PC `0x40258c8d` in `stop_dig_rx`, with a genuine generic read32 log
at `0x60009a2c`. Exact SDK L32I.N bytes and first-panic A3 independently join
that address. No artificial PC-change condition or successful connection is
used as a test oracle. All later static host1 tuples remain distinct from
this single observed station completion.

Both diagnostics close through QMP/EOF with zero controller errors. Station
initialization, association, DHCP and packet acceptance remain false; only
NVS sector `0x9000` changes in the private flash copies. Seven companion
products, including RISC-V, are retained rather than rebuilt. Actual positive
owners close naturally without input drift or forced cleanup. See the
[sanitized actual-output summary](validation/esp8266-rf-i2c-host1.json).

Preserve the previous unsupported-host observation, preparation negatives,
all immutable cases and original source authority. No board experiment,
Flash write, installed-runtime replacement, association, DHCP or packet result
is implied by this model qualification. The separate family-only identification
does not establish analog-register semantics or running firmware behavior.

## Preserved fixture and preparation negatives

The first compatibility attempt has a completed classic-ESP32 outer positive
and 77 C TAP positives before the new host1 gate fails. Its compact
`-global esp8266.sar.rf-i2c-host1-approx=on` is parsed as an invalid class;
it never enables the option. The correction uses explicit
`driver=esp8266.sar,property=rf-i2c-host1-approx,value=on` in exactly the two
new test-argument strings. No model, observer, timing or assertion is changed
to satisfy that fixture. The failed C row remains negative; it is not evidence
that all inner guests had clean QMP closure.

The first thin test-only compiler packet then omitted `baseSourceRoot` while
carrying the retained header namespace guards. Its owner returns before
worker output/receipt creation; source inspection identifies the missing
required authority. No compiler product was produced and the original
envelope remains unchanged. A fresh packet restores that field and checks
the reused actor's required schema before writing its manifest. Its one C
compile and complete link pass naturally; the emulator is unchanged.

The completed continuation reuses only the actual classic outer positive,
reruns the failed controller as a whole and runs the 22 never-run suffix rows.
Their actual positive closure satisfies the composed compatibility prerequisite
for the subsequent Hello/station runs; the original family is never relabeled
passed.

## Next finite model stage

Establish the `stop_dig_rx` access and following RMW contract at `0x60009a2c`
from the actual SDK/ROM and appropriate physical reference. Keep field names,
reset state, receiver enable/disable and timing effects distinct until proved.
Do not add generic zero/ones reads or fabricate calibration/network success.
The earlier host0/block-`0x63` SDM calls are separate static evidence and have
not become the observed next boundary on this station path.

## Later physical reference

The human has made a board available, but its current port/family binding must
be reconfirmed after reconnecting devices. No port is opened in this stage.
Use a separately frozen diagnostic and verified current preimage/restore
transaction for any later physical run. A useful next instrumented station
fixture would record the actual SDK internal-I2C call arguments/results at
selected boundaries, preserving every original call and return. Establish
the real callback layout/ABI first; any hook must reside in appropriate IRAM,
use bounded DRAM records, and avoid UART or allocation in the critical path.
These are unimplemented preparation requirements, not an executed reference.
Loader-state samples alone cannot establish running-driver register defaults,
PLL timing or RF calibration behavior.
