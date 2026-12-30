# ESP8266 SDK RF-init software word

## Qualified software boundary and next dependency

The [qualified antenna-startup stage](validation/esp8266-ant-init-20261230.json)
reaches a 32-bit read at `0x600005e8`, PC `0x40257c8b` in
`chip_v6_rf_init +0x43`. This requires the explicitly supplied synthetic BB
sample `0` and antenna-startup approximation. Station initialization,
association, DHCP, packet exchange and yoRadio remain unqualified.

The [fresh RF-init qualification](validation/esp8266-rf-init-word-20261230.json)
now passes this word with explicit synthetic inputs `0` and `0x28123456`.
Both station diagnostics reach a custom RTC clock-profile rejection at
`0x60000710`, PC `0x40257cb9`. The unchanged ordinary and earlier optional
profiles preserve their previous first-access boundaries. No network
initialization or connection result is inferred from clean diagnostic collection.

The unchanged official SDK revision is
`89a3f254b63819035f65d9c5dcdae8864f1a6a8a`; the station ELF identity remains
the one recorded in [the antenna contract](ESP8266_ANT_INIT.md).

The retained original `libphy` object and its static listing identify these
software operations on the word:

| Operation in `chip_v6_rf_init` | Software effect |
| --- | --- |
| Read, AND `0xfe7fffff`, write | Clear bits 23 and 24. |
| Read, AND `0xf7ffffff`, write | Clear bit 27. |
| Conditional read, AND `0xfe7fffff`, OR `0x00800000`, write | Clear bit 24 and set bit 23, depending on the SDK's `init_rf_no_cal` data byte. |

The first 145 function bytes join the current ELF exactly after excluding only
sixteen relocated L32R literal operands. Those actual operands and their target
words were checked independently. The existing LX106 `uimm16x4` decoder forces
the upper sixteen bits before shifting and uses the aligned `PC + 3` base;
this applies even when the encoded immediate's high bit is clear. The original
unlinked function is 414 bytes and the linked function 402 bytes; later bytes
are not covered by this early-function comparison. Initial inspector size and
immediate-range mismatches remain inspector negatives, not guest failures.

The retained SDK sleep function also accesses this address. This establishes
another software user, without establishing a physical reset, power, clock or
RF meaning. The public [ESP8266 TRM](https://documentation.espressif.com/esp8266-technical_reference_en.pdf)
does not supply the field contract used here. Official ESP8266 definitions
take priority over ESP32-family implementations; see the
[reuse review](ESP8266_REUSE_REVIEW.md). No third-party implementation or new
firmware was downloaded. The bounded loader observation below is separate
from the SDK instruction evidence.

## Qualified experimental model

The candidate adds independent startup property `rf-init-word-approx` to the
existing private `esp8266.phy-config` device. It defaults to false; the separate
four-byte region stays disabled unless selected. The station tool's explicit
`--rf-init-word-approx` option records the selection separately from the BB
sample and antenna profile.

**OUR APPROXIMATION:** an enabled region is a latch initialized from the
explicit startup configuration `sdk-rf-init-word`. The default input is zero;
this is a model policy, not a measured silicon reset value. The input alone
does not enable the region. A write must be idempotent or exactly one of the
three software transformations in the table above, applied to the current
word. All other bits must therefore remain unchanged. Other updates and
partial or unaligned writes are rejected without mutation. Both startup
properties are immutable after realization and persist reset; the current
latch returns to the configured input on model reset.

These are model policies, not established silicon defaults. There is no RF
calibration, ready/CCA signal, power or clock effect, IRQ, CPU reset, entropy
change, antenna effect or coupling to the other approximation options. Later
addresses in the SDK function remain separate unsupported boundaries.

The fresh offline build completed successfully: both system emulators and
seven test executables were produced, with no changed inputs, timeout or
forced cleanup. The actual compatibility prefix passes all 65 C tests,
seventeen component cases, NMI and the classic ESP32 RNG case. Its composed
successor completes all eighteen controllers, including existing ESP32/C3/S3
behavior, four C2/C3 receive methods and native RGB/GDMA checks. The C tests
cover four fixed synthetic initial words across
all 32 option combinations, exact software RMW sequences, preservation of
other fields, rejected values/widths/neighbors, startup immutability, configured
reset input and independent sample/antenna/RTC/clock checks.
Twenty-one station-observer and eighteen retained SDK-observer methods pass in
ordinary Python and with optimization enabled, including the three new
initial-word controls. Source checkpatch reports zero errors/warnings over 312 changed lines
with sign-off checking disabled for the headerless source diff. The original
missing-sign-off result and a corrected long-comment warning remain retained.

The branch subsequently received the main RGB/GDMA security corrections by
normal merge. The earlier thin compiler capsule remains withdrawn and never
run. Fresh preparation now selects the merged tree, seven explicit source
overlays, both system emulators and seven test executables, including the new
RGB and GDMA unit tests. That first full packet is also withdrawn and never
run after the physical observation motivated explicit initial input and field
preservation. Its source review remains historical. A fresh successor must
bind the seeded source. That seeded successor has now compiled successfully;
preparation and branch merges alone do not qualify its runtime behavior.

The following existing Xtensa UART fixture failed before setup because its
temporary UNIX socket path exceeded the platform's 108-byte limit. Its inner
qtest reached the declared per-row timeout; the outer owner then collected a
negative result with unchanged inputs and no remaining processes. This is
retained as a setup negative, not an RF-model failure or full compatibility
pass. A fresh short-path successor is prepared for that complete failed row
and the fourteen never-run suffix rows. It reuses the three completed positive
controllers without relabeling the original run. The declared longest socket
is 84 bytes, leaving 24 bytes below the limit. The successor completes all
fifteen rows with zero exits and unchanged inputs. Native RGB reports 4,430
always-on checks and 24 rejected inputs; GDMA reports 19,875 checks.

Fresh unmodified SDK Hello World completes eleven accepted-UART-LF virtual
delays within +/-2%, actual cold/warm ROM execution and two greetings. The
maximum absolute virtual-delay error is 0.039983%. No host reset, ROM/SDK patch
or frequency scaling is used. All five station profiles collect QMP/EOF
cleanly with zero controller errors; only each private SDK NVS sector changes.

## Bounded physical observation

Two read-only snapshots of this word on a locally connected ESP8266, in the
ROM download loader at 115200 baud, agree. Bit 27 is set, bits 23/24 are clear,
and other nonzero fields exist. Raw values remain local and are not hardcoded
in source or selected as test values. No physical register write, Flash
command, RAM-stub upload or RF operation was requested. The serial owner closed
naturally and requested normal-boot reset; it did not observe firmware boot.

This observation contradicts treating a zero-only word as a general physical
specification. It does not establish the active SDK's initial value, power-on
reset behavior, write effects, field meanings, clocks, IRQs or calibration.
The configured input and shape-checked writes remain explicit software
approximations. Further physical stimuli need their own bounded reference
case, preserving the existing firmware and unknown fields.

## Next: source-bound RTC profile

The linked SDK's already joined early instruction prefix reads the current
model clock-power word, ORs bit 25 and writes it back at `0x40257cb9`. The
current model admitted `0xf0000000` earlier; this source path therefore requests
`0xf2000000`, which its clock-profile list rejects. This is a source-derived
word, not a sampled live CPU write or established silicon clock definition.

Both new diagnostics retain the actual custom rejection message. Their optional
generic `firstInvalidAccess` field is absent because that parser does not
recognize this clock-profile-specific message. Do not fabricate a generic
fault object or nonzero controller-error count. The next implementation needs
a separate explicit contract and finite qualification; RTC source, clocks,
IRQs, readiness and reset behavior have not been changed at this checkpoint.
