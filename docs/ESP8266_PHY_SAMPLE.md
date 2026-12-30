# ESP8266 SDK BB sample input

## Evidence and current status

The SAR-qualified station diagnostic originally reached a read at `0x60009800`,
PC `0x40104c03`, `phy_get_bb_evm +0x4b`. Its original result is retained in
[the SAR qualification](validation/esp8266-sar-station-20261230.json).
Station initialization, association, DHCP and packets are still unqualified.

The bound official SDK station ELF identifies the 82-byte function. It sets
and clears SAR `0x60000d48` bit 0, selects one of the two already modeled PHY
configuration words at `0x60009d74` using eFuse word2, then reads `0x60009800`.
Its final `EXTUI a2, a2, 16, 13` returns bits 28:16 without a ready-bit poll in
this function. These instructions establish a software data-field boundary;
they do not establish what physical quantity the field represents, its units,
validity, cold value, capture deadline or dependency on an RF signal.

The public [ESP8266 TRM, version 1.7](https://documentation.espressif.com/esp8266-technical_reference_en.pdf)
does not describe this address. The community
[memory map](https://github.com/pfalcon/esp8266-re-wiki-mirror/blob/master/Memory_Map.mw)
labels the surrounding PHY range as unconfirmed. Neither source supplies a
field-level contract. No implementation code or firmware was downloaded from
other emulators, and no physical register measurement was made for this stage.

The [fresh qualification](validation/esp8266-phy-sample-20261230.json) passes
three C translation units/two ordered links, all 61 C tests and sixteen existing
compatibility controllers. Two corrected startup-range cases reject invalid
values for the required reason. A fresh full Hello World passes eleven +/-2%
virtual delays, real warm ROM entry and a second greeting. Twelve station and
eighteen retained SDK observer methods pass ordinary and optimized Python.

The ordinary station still faults on `0x60009800`. With the explicitly supplied
synthetic value `0`, it passes that read and reaches `ant_switch_init +0x76`,
PC `0x4025a21a`, reading `0x60009b00`. Both diagnostics collect cleanly; station
initialization and networking remain unqualified. The initial range-test setup
negative is retained: missing boot input prevented reaching PHY realization.
Only those two commands were corrected with the existing synthetic ROM; the
sixteen passing controllers were not replayed or relabeled.

## Explicit synthetic input, not an RF measurement

**OUR APPROXIMATION:** the existing chip-private `esp8266.phy-config` device
has a separate four-byte region at `0x60009800`. It is disabled by default,
preserving the previously unmapped access and station fault. The existing
`0x60009d74` implementation is unchanged.

| Startup property | Model contract |
| --- | --- |
| `bb-sample-approx`, default `off` | Explicitly enables the synthetic input region; this is not a hardware ready/valid field. |
| `sdk-bb-sample`, default `0` | Supplied unsigned 13-bit input, range `0..8191`. Values outside that range fail device realization even when the region is disabled. The default number is not a claimed silicon reset value. |

An enabled aligned 32-bit read returns the configured sample in bits 28:16;
all remaining bits are zero by model policy. Writes and unsupported widths
are rejected without changing the input. Both properties are startup-only.
The sample is configuration and persists through reset; the independent
configuration-word latch retains its existing reset-to-zero behavior.

The input does not model a SAR-triggered capture, measurement pipeline,
latency, calibration result, ready/valid indication, IRQ, clock change or RF
operation. It does not draw entropy or replace SDK/ROM functions. Do not tune
the supplied value to manufacture station acceptance.

The station controller accepts an explicit `--sdk-bb-sample` value, forwards
the two QOM settings and records that the input was supplied and is not
physically qualified. Without this option its launch profile is unchanged.
Clean collection remains separate from initialization and network acceptance.

## Qualification contract and remaining scope

1. Completed: compile the private PHY device, its enclosing board layout and
   the C tests; retain exact provenance for all other objects and ordered link
   arguments. Compilation alone does not qualify the new register behavior.
2. Completed: test default/off/on behavior across the existing startup options,
   nontrivial and endpoint samples, unsupported writes/widths, startup range errors,
   startup-only properties, reset retention and independent config/RTC/clock
   behavior. QTest discards `MemTxResult`; its readback cannot prove that code
   or CPU exception delivery by itself.
3. Completed: run meaningful affected-model compatibility and the complete
   unchanged Hello World cycle with eleven +/-2% virtual-delay checks and
   normal restart.
4. Completed: preserve the ordinary station's unsupported-read boundary, then
   collect a fresh diagnostic with recorded synthetic input `0`. The actual next
   dependency is the `ant_switch_init` read at `0x60009b00`; neither diagnostic
   establishes RF or network success. Its field meanings require separate
   source/spec review before another model change.

Physical reference work, if later needed, follows the separately bounded
[UART/RAM measurement plan](ESP8266_PHYSICAL_REFERENCE.md). A ROM-loader
snapshot alone would not establish a running PHY capture contract.

The later [antenna-startup qualification](ESP8266_ANT_INIT.md) preserves both
boundaries above while adding an independent default-off three-word profile.
With both that profile and the same sample `0`, the station proceeds to the
actual read at `0x600005e8` in `chip_v6_rf_init`. Physical sample meaning and
station/network acceptance remain open.
