# ESP8266 SDK digital-RX software-word subset

This collected successor follows the [internal-I2C host1 subset](ESP8266_RF_I2C_HOST1.md).
It implements two explicitly enabled software words and advances the official
station path. It does not implement a receiver, RF calibration or networking.

## Exact software evidence

The retained official station ELF independently supplies all 41 instructions
(107 bytes) of `start_dig_rx` at `0x40258c40..0x40258c7d` and `stop_dig_rx` at
`0x40258c84..0x40258cb0`. Six original literals establish the two new words,
their masks and the already implemented companion:

| Word | Checked SDK access | What remains unproved |
| --- | --- | --- |
| `0x60009a2c` | Stop saves the full word in A2, then clears bit19. Start writes its caller's saved A2 back. | Physical bit meaning, hardware-updated fields and reset value |
| `0x60009b08` | Stop sets bit27; start clears it, preserving other fields. | Receiver/RF coupling; existing antenna/PBUS profiles remain separate |
| `0x60009b60` | Start reads/sets bit0/writes, then reads/clears bit0/writes. | Physical meaning, waveform, duration or completion effect |

This reconstruction describes the verified instruction sequence; it is not
original vendor C or a hardware specification:

```c
uint32_t sdk_stop_dig_rx(void)
{
    uint32_t saved = read32(0x60009a2c); /* SDK returns this unchanged in A2. */
    write32(0x60009b08, read32(0x60009b08) | BIT(27));
    write32(0x60009a2c, read32(0x60009a2c) & ~BIT(19));
    return saved;
}

void sdk_start_dig_rx(uint32_t saved)
{
    write32(0x60009b08, read32(0x60009b08) & ~BIT(27));
    write32(0x60009b60, read32(0x60009b60) | BIT(0));
    write32(0x60009b60, read32(0x60009b60) & ~BIT(0));
    write32(0x60009a2c, saved); /* A software restore, not proof of RF readiness. */
}
```

The reviewed AGC wrapper functions only dispatch through a function table;
their names do not independently establish these words' hardware behavior.
No direct mask-ROM access to `0x60009a2c` was confirmed by the bounded candidate
scan; a complete control-flow absence claim is not made.

The ROM does corroborate **different fields in the same second word**:
`rom_set_noise_floor` and `rom_start_noisefloor` access base `0x60009a00` plus
`0x160` (`0x60009b60`) and `0x164` (`0x60009b64`). Their 39 instructions and
four literals were byte-joined. The former applies mask `0xfffd7ffd` then OR2
to the first word; the latter ORs `0x28002`. Both preserve bit0. Their separate
low9/low12 field changes at `0x60009b64`, and bit1/15/17 changes at `0x60009b60`,
remain unsupported by this subset. Function names do not establish a calibrated
measurement, automatic completion or hardware reset. The
[commented ROM listing](rom/esp8266-rom.annotated.txt) now marks these eight
accesses without changing any instruction/data row or retained ROM byte.

## Explicit approximation

`esp8266.phy-config` appends two four-byte regions. The independent
`dig-rx-control-approx` property defaults off. `sdk-dig-rx-control` and
`sdk-dig-rx-toggle` are declared synthetic startup inputs; their model defaults
of zero are not silicon reset values. Reset restores those configured inputs.

**OUR APPROXIMATION:** aligned 32-bit software readback, idempotence and changes
to bit19 or bit0 respectively. Other fields and partial/unaligned accesses
reject without mutation. Restoring a saved control word is supported when it
only restores bit19; arbitrary writes to unknown surrounding fields reject.
No automatic coupling exists between either new word and the companion.
The latter retains its existing antenna/PBUS profile requirements unchanged.

These latches have no RF reception, ready/calibration output, sample generation,
clock, timer, interrupt, CPU-reset or power effect. The station controller
requires both explicit typed 32-bit inputs when the option is selected and
rejects unused or malformed inputs before I/O. All required operations and
checks remain active under Python optimization.

## Actual qualification

The three private PHY/board/qtest compilations and two complete ordered links
pass. Current host1 SAR and RTC objects and seven companion products are
retained with their actual producer authority; RISC-V is not rebuilt.
The exact parent source bodies remain preserved apart from the declared
private additions and observer options.

All 84 C cases pass without skips. The complete 25-row compatibility graph
passes eighteen preceding controllers, the retained real-ROM component,
five expected startup rejections and the new SDK leaf component. The latter
relocates both **byte-identical** SDK leaf bodies and their six literals
together into IRAM. Two passes execute two actual start and two stop entries,
verify returned A2 and all saved/cleared/restored words, and perform one
component-only host reset. This is separate from ordinary SDK boot.

The unmodified Hello World also passes its original complete cycle: eleven
virtual delays within +/-2%, two ordered ROM entries and two greetings, with
no host reset. Observed delay range is 999,600.170..1,000,228.245 us; maximum
absolute error is 0.039983%. Physical and host-wall timing are not qualified.
Pure controls pass ordinary and optimized Python: 42 station controls, five
SDK-fixture controls, eleven completion-evidence controls and six separate
saved-order controls.

## Preserved counter-phase negative

The first default station family remains **owner-negative**. Its guest exits
zero with a clean diagnostic/QMP/EOF and the expected read `0x60009a2c`, panic
PC `0x40258c8d`. An inherited worker incorrectly requires the later stopped
host1 counter to be positive. Actual stopped counter is zero, while the exact
log contains one initial host1 completion **before** the unsupported read.
The first panic prefix and the later counter inspection are different phases;
a device reset clears that counter. No atomic first-panic counter, reset
reason or timing conclusion is inferred.

A distinct file-only assessment retains that owner-negative result and proves
the clean default diagnostic from unchanged data. The corrected helper binds
the exact compiled SAR source, a bounded whole-line initial-command event,
its order before the first generic rejection when present, and the typed
actual post-stop counter, including zero. It never changes that counter or
relabels the original result. Early preparation variants remain unrun; the
one fresh enabled guest is separate. No compatibility/Hello/default guest is
replayed to repair this observer.

The enabled diagnostic passes through the initial read and one accepted RX
write. A separate file-only assessment proves the initial I2C completion
occurs **before the first accepted RX write**, with inverted-order negative
controls. Both diagnostics change only NVS sector `0x9000` in private Flash
copies. All actual owners are naturally collected; no serial port, board
firmware or installed runtime is changed by this stage. See the
[sanitized actual-output summary](validation/esp8266-dig-rx-control.json).

## Next actual boundary

The next panic again occurs in the SDK RAM wrapper at `0x4010481a`, but it is
a **different command** from the earlier initial register-zero write. Exact
S32I.N bytes `d90f` and first-panic A15/A13 join write32 `0x60000d04`, host1,
block `0x62`, register **1**. Its write bit is set and reserved bits are zero.
The generic invalid-access key is absent; this address/operation comes from
the instruction and its actual first-panic operands, not an invented MMIO log.

Establish this later tuple and its callers before extending the analog bank.
The prior static SDM helper targeting host0/block `0x63` remains different
evidence. Station initialization, MAC/DMA/IRQ, association, DHCP, packets and
our actual ESP8266 yoRadio remain open. Any later physical reference needs its
fresh port/family, preimage/program/observe/restore and finite ownership gates.
