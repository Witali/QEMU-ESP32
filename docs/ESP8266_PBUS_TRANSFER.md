# ESP8266 synthetic PBUS transfer subset

This successor is collected after the
[mode-control checkpoint](ESP8266_PBUS_CONTROL.md). It is an explicit
functional approximation, not an analog/RF or complete Wi-Fi model.

## Source contract and assumption

The retained official SDK packs a command as
`(old & 0xffff0001) | 2 | (reg << 2) | (data << 5) | (selector << 14)`.
The corresponding mask-ROM force function polls the separate status bit31
and then clears command bit1 in software. The SDK packed-window reader uses
the already byte-joined table `[0,2,4,5,7,9,11,12]` and nine-bit extraction.
Its 32 read selections alias fourteen fields in five shared words, including
the index12/index14 overlap. Reader selector4 aliases selector3.

Those facts establish encoding and reading geometry. **They do not establish
that physical force writes mirror into that window.** Treating a command as
an update to the corresponding packed field is our synthetic register-file
assumption. Initial window values are declared software inputs, not measured
calibration or hardware reset values. No ready/status value is tuned to make
the SDK pass.

The raw command decoder supports canonical observable selectors 1..3,
register bits4:2 and data bits13:5, preserving mode bit0 and the upper sixteen
bits. It cannot recover an original C argument whose overflowing OR-packed
encoding is identical to another valid packet. Validation claims therefore
apply to observable words, not the original caller arguments. Selector4
commands and other upper-field changes remain rejected until qualified.

## Explicit model behavior

`pbus-transfer-approx` defaults off and requires both existing mode-control and
status-word profiles. Startup rejects a supplied busy bit31, high command
strobe bit1 or unqualified control bit16. It never silently clears those input
conditions. Mode0 packets are rejected; the supported SDK path uses mode1.

The five startup properties `sdk-pbus-read-word0` through `word4` declare the
initial words at `0x600005a4..0x600005b4`. They do not enable the region.
Aligned 32-bit reads expose one shared window; direct guest writes and
unsupported access widths return errors. Reset restores the configured words.

```mermaid
flowchart LR
    A[Mode1, strobe0, idle status] --> B[Validate rising-strobe packet]
    B --> C[Busy bracket]
    C --> D[Update one packed field and model counter]
    D --> E[Complete synchronously, keep strobe1]
    E --> F[Guest explicitly clears strobe]
    F --> A
```

The bracket is within one synchronous callback: modeled wire latency is zero,
and a guest cannot observe an intermediate busy interval. Completion follows
the actual modeled field update. All other status bits, including ready
bit30, stay unchanged. Reads do not clear command bit1. A high-strobe identical
write never recommits; changing the payload without a new rising edge rejects
without changing command, window, status or counter.

`model-pbus-transfer-count` is an unconditional read-only QOM diagnostic, not
an MMIO register or physical counter. It counts successful synthetic commits
and resets to zero. This makes edge/idempotence controls observable under
both QTest and TCG. Migration remains explicitly unsupported as before.

No RF measurement, calibration completion, ready state, IRQ, timer, CPU clock,
power or reset effect is synthesized. Old profiles and every other chip retain
their previous behavior when this option is off.

## Collected qualification

The implementation adds independent literal-packet controls for all fourteen
fields and 32 read aliases, reserved-field preservation, nonmutation on error,
edge/idempotence, widths, immutable properties, reset and absence of fabricated
status/IRQ/time effects. Five finite startup-rejection controls must prove the
configuration guards rather than infer them from a successful boot. The actual
new products pass all 78 C cases without skips, the eighteen preceding
compatibility controllers, one ROM component controller and five startup
rejections. These are nineteen natural exit-zero rows and five expected
exit-one rows with required error text, not twenty-four exit-zero children.

A synthetic component ELF embeds the unchanged already-local 64 KiB ROM and
calls its actual force/read functions. It supplies the checked SDK selector
table in RAM, checks interleaved write/read aliases and command software-clear,
then repeats after a component reset. Filtered execution traces and the model
counter prove actual function execution and three commits per pass. The actual
filtered trace contains six force entries and ten read entries across the two
passes; both mailboxes match. All 65,536 embedded ROM bytes are unchanged.
This direct ELF component test is separate from normal SDK boot/restart.

Thirty-six observer controls and five fixture-layout/isolated-CLI controls pass
ordinary and optimized Python without starting a guest. The unchanged full
Hello World completes eleven +/-2% virtual delays, normal ROM restart, two
ordered ROM entries and two greetings. Delays are 999,600.170..1,000,228.245 us;
maximum absolute error is 0.039983%. This is deterministic virtual-time
qualification, not a wall-clock or physical-clock claim.

With earlier explicit profiles retained and transfer disabled, the station
preserves its packed-store panic PC `0x402560c6`. With transfer enabled and
five fixed synthetic initial words of zero, it advances to PC `0x4010481a` in
`rom_i2c_writeReg`. The first guest panic frame gives address `0x60000d04` in
A15; the exact SDK instruction stores A13 there. Its command selects ROM host
ID 1, block `0x62`, register 0, with write bit24 set. The generic invalid-access
field and EXCVADDR observation are absent; this classification is a separate
first-panic-register/instruction join, not an invented MMIO log record. Raw
command data and captures are not published.

Both station runs are clean diagnostic collections with initialization,
association, DHCP and packet acceptance still false. Only sector `0x9000` of
each private flash copy changes. No physical board, installed runtime, shared
CPU or other chip implementation was changed. All finite owners and guests
close naturally with unchanged inputs. Seven companion products, including
RISC-V, are explicitly retained rather than rebuilt. See the
[sanitized actual-output summary](validation/esp8266-pbus-transfer.json).

The first isolated prepare-only invocation failed to import a local helper;
dependent metadata preparation then stopped before it had a compiler owner.
Both negatives and the partial, never-run case are retained. An explicit
trusted local import path, a real isolated-CLI regression control and a fresh
constructor prerequisite check address that preparation issue. No emulator
or firmware failure is inferred from it.

## Next finite stage

Establish the odd-host internal-I2C address/packing/state contract from the
actual SDK and ROM. The existing SAR approximation selects ROM hosts 0, 2 and
4; do not alias new host 1 onto its existing array slot for ROM host 2. Preserve
those bank, error, busy, reset and clock contracts and qualify any extension
independently. A software register-file approximation must remain explicitly
identified; calibration, RF readiness, MAC/DMA/IRQ and networking require their
own evidence. Do not tune synthetic values to force a connection result.
