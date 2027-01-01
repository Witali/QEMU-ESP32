# ESP8266 SDK channel-control field at 0x600005c8

This collected, default-off word profile advances the official SDK station
past the next read in `ram_set_channel_freq`. It follows the
[internal-I2C channel subset](ESP8266_RF_CHANNEL.md); it does not implement
RF calibration, a clock controller or a network frontend.

## Exact software contract

In the retained ordinary SDK ELF, `ram_set_channel_freq` starts at
`0x40257510` and occupies 641 bytes. Its entry reads `0x600005c8`, ORs
`0x00f00000` and stores the word. Its exit reads the same address, ANDs
`0xff0fffff` and stores it. Twenty-one selected instructions and the three
literal words join the original ELF bytes. The actual first station panic
before this change is the entry `l32i.n` at `0x4025752e`.

These operations set and clear **bits 20–23**. The earlier sleep code's
bits 16–17 at the same address are a separate field and remain unsupported
for writes. No physical enable, reset, clock-gating or PLL meaning is
assigned merely from the function name or paired operations. This stage
does not establish an Espressif field/reset specification or an equivalent
ESP32/S3 register.

## Bounded board reference

A separate physical reference used only the ROM-loader SYNC and fixed
READ_REG/WRITE_REG operations: this target and two common ROM liveness
anchors, with the SDK mask applied to every write. Before any modification,
the original masked field was saved durably. The declared sequence set the
field, read it, cleared it, read it, then restored and checked the original
masked field. No Flash, RAM stub, device-identity or other-port operation
was issued.

The observed set and clear readbacks match the requested masked operations;
the other bits in these samples remain unchanged. Original masked-field
restoration was verified, and serial/process ownership closed naturally.
There was no timeout, forced cleanup, recovery or input drift. Normal boot
was requested afterward; application boot was not observed.

This reference was made **in the ROM download loader after reset**, not
inside running SDK channel programming or at cold power-on. It supports
masked readback in that condition, but establishes no RF/clock consequence,
physical reset value or calibration result. Actual word values, journals,
identities and recovery fingerprints remain local and ignored. The
[public result](validation/esp8266-rf-channel-control.json) contains only
sanitized relationships and software evidence.

Fourteen mocked protocol/recovery controls pass both ordinary and optimized
Python. They cover durable journal-before-write, fixed address/mask, mixed
original-field restoration, checked replies, deadlines, partial writes,
negative-trial preservation, closure and restore-only recovery. A mismatched
set readback remains an observation, rather than being forced to count as
successful hardware mirroring. Original-field restoration remains mandatory.

## Explicit model approximation

The independent `rf-channel-control-approx` property defaults off. The word
and MMIO region are appended to the ESP8266-private PHY device without
changing previous region indices. `sdk-rf-channel-control` supplies the
initial software word. The diagnostic CLI requires both the profile and an
explicit uint32 input, for example:

```text
--rf-channel-control-approx --sdk-rf-channel-control 0
```

That zero is a **declared synthetic input**, not the captured board word or
a claimed silicon reset value. The handler supports aligned 32-bit reads,
idempotent writes and exactly the SDK's set-all/clear-all operations over
bits 20–23, preserving every other input bit. Partial field changes,
surrounding-field writes and unqualified access widths fail without mutation
at this device boundary. QTest does not expose MemTxResult; its tests prove
survival/nonmutation, separately from source/dispatch error semantics.

**Our approximation:** storage is synchronous and model reset restores the
configured initial input. The board reference did not measure that reset
policy. No ready status, PLL lock, RF calibration, IRQ, timer, clock or CPU
reset effect is synthesized. Comments in the source retain these limits.

## Actual functional result and remaining work

The new private PHY/board/test build completes all five compile/link stages.
All 26 compatibility controllers and 90 unskipped C methods pass; the previous
87 method bodies remain unchanged. Existing ESP32/C3/S3, RGB/GDMA, receive,
real-ROM and SDK leaf-component checks remain positive. Fifty pure observer
controls pass in ordinary and optimized Python.

Stock Hello World retains eleven nominal one-second delays within +/-2%,
two ordered ROM entries and two greetings, without a host-injected reset.
Raw accepted UART LF timestamps give 999600.170 to 1000228.245 microseconds;
maximum absolute virtual error remains 0.039983%. This is not physical or
host-wall timing calibration.

With this new word profile off, the station retains read32 `0x600005c8` at
PC `0x4025752e`. With it on and fixed synthetic input zero, an actual accepted
field write follows the channel-byte command. The next first panic is a
different internal-I2C command: **write32 `0x60000d00`, host0/block `0x63`/
register 1**, PC `0x4010481a`. The first-panic operands and exact SDK `d90f`
store independently identify that command. The generic invalid-access key
is absent; the derived address must not be described as a reported generic
access or a host1 failure.

Both station diagnostics close naturally with QMP/EOF, unchanged inputs and
no collection errors. Only sector `0x9000` in their private guest Flash
copies changes. SDK station initialization, association, DHCP and packet
exchange remain unaccepted; installed runtimes remain unchanged.

Next, inspect the host0/block `0x63`/register 1 caller and extend the passive
running-SDK observation if appropriate: the previous trace's host0 target
list covered registers 0/3/4/5 and therefore did not capture register 1.
Do not infer its value or RF effect from those other registers. A future
instrumented-board run needs its own final-image/ABI and full preimage/restore
gates. The complete Wi-Fi/network and actual yoRadio goals remain active.
