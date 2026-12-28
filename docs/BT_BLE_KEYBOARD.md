# Synthetic BLE keyboard implementation contract

The human resumed only this work from the separate BLE roadmap at main
`7379bd043e50f38684e7cb533dc35c1fd8405e3d`. Branch
`codex/ble-keyboard-qemu` starts at qualified profile documentation tip
`d6ba7293aaf068bcefbc821200d52b88f5c09290`, whose tested implementation is
`642099902c74e8847261b297934a675ce8bb3615`. The paused Classic SDP/Report
branch is not an implementation dependency. No installed/runtime promotion,
publication, physical Bluetooth or COM access follows from this contract.

This document defines the source contract; collected evidence is listed below.
It is not a model/firmware qualification. QEMU owns the
model, native and model test launchers. PowerManga owns firmware and physical
hardware. Freeze the actual external-controller NimBLE/UART2 H4 configuration,
security/store policy and image with that owner before its guest runs. Real
host initialization and established host/security libraries must execute;
vendor initialization success stubs and fabricated HID callbacks are excluded.

## Opt-in wire fixture

`profile=ble-keyboard` selects a fixed public synthetic peer, independent of
the default Classic keyboard, Classic mouse, public LE sensor and LE data
profiles. No host-device identity, Windows bond or real input is consumed.
Use existing H4 framing, ACL128/one controller credit, bounded queues,
ATT MTU23 and whole-system reset/producer-stop/FIFO/parser ownership. Native
and real UART2 tests must keep the previous profiles' bytes and admission
controls. Public/random address types are not interchangeable; unsupported
privacy, extended advertising and PHY operations cannot manufacture success.

Legacy advertising contains HID1812, Battery180F, DeviceInformation180A,
keyboard appearance and the fixed fixture name. It remains finite, with no
background radio/timer. The new profile alone adds HIDS handling on ATT CID4.

| Handles | Attributes / behavior |
| --- | --- |
| 1–8 | Existing GAP/GATT layout; keyboard appearance for this profile |
| 9–12 | Battery service, Battery Level read/notify and CCCD |
| 13–15 | Device Information service, PnP ID with unassigned diagnostic vendor |
| 16–17 | HID service and included Battery service |
| 18–19 | HID Information, read |
| 20–21 | Report Map, read/long read, single ID1 keyboard plus LED output |
| 22–23 | HID Control Point, Write Without Response, Suspend/Exit Suspend |
| 24–25 | Protocol Mode, Read/Write Without Response, Report1 by default |
| 26–29 | Input Report, read/notify, CCCD, Report Reference(ID1/Input) |
| 30–32 | Output Report, read/write/write without response, ID1/Output reference |
| 33–35 | Boot Keyboard Input, read/notify, independent CCCD |
| 36–37 | Boot Keyboard Output, read/write/write without response |

Report and Boot input values contain eight USB bytes: modifiers, reserved,
six usages. HIDS notifications do not prepend the Classic HIDP header or
Bluetooth Report ID; Report Reference carries ID/type. LED output is one
five-bit field. Protocol selection routes input to the corresponding enabled
CCCD. No subscription, suspension, invalid/duplicate usage, unencrypted state
or queue saturation may silently admit/drop an input. Current-state reads,
long-read offsets, properties, invalid handles/lengths/values and no-response
command semantics require independent wire controls. Disconnect/reset clears
subscriptions, held input, LEDs, suspension and protocol selection.

## Security seam to freeze with firmware owner

HOGP requires bonding and encryption. Public sensor/data behavior is not a
keyboard-security policy. Service/characteristic declarations remain
discoverable; operational service values must retain encrypted admission.
The source-reviewed diagnostic-only positive uses an explicitly public synthetic
pre-provisioned store record, normal NimBLE lookup/security initiation and
standard HCI re-encryption events. Missing/wrong fixture and failed encryption
must reject; neither real keys nor SMP/crypto implementations are introduced.
Root approved the source seam before compilation: the store record uses the
fixed public peer, keysize16/authenticated1/sc1, zero EDiv/Rand and public test
octets0x31–0x40. Only the named profile accepts that HCI Start Encryption
fixture; wrong bytes produce a failed event. The guest uses standard
`ble_store_write_peer_sec` after genuine store initialization, then ordinary
NimBLE lookup/re-encryption, with missing/wrong/auth0/keysize15 negatives.
Actual target configuration and callback admission must still be source-bound
and tested. A synthetic encryption
event simulates controller state; it is not link-layer encryption evidence.
Real firmware security/library paths and debug-key exclusions stay intact.

The pinned SDK forces host privacy on ESP32 regardless of its Kconfig flag.
The source-only proposal to disable it was ineffective and never compiled.
The genuine guest retains that SDK default and real SC-only/MITM/authenticated
encryption/keysize16 checks. The firmware owner selected standard HCI LE Rand
through an established QEMU entropy API for fresh-store startup, with honest
failure and no constant production fallback, custom crypto, local-IRK hook or
host/HAL bypass. Deterministic injected entropy is limited to native tests.
The new command and actual guest remain separate source-bound gates; public
address discovery does not qualify privacy/RPA, first pairing or cryptography.

LE Rand (`0x2018`, Core Vol4 E7.8.23) is available only on the new profile.
The core requests exactly eight bytes through its embedding callback. The QEMU
wrapper binds it to `qcrypto_random_bytes`, independently of `-seed`, with no
guest/QOM selector for test entropy. In this reviewed `--enable-gcrypt` build
the existing QEMU crypto initialization precedes chardev creation and selects
`gcry_randomize(..., GCRY_STRONG_RANDOM)`. This identifies the established
library path; it is not a measurement of entropy quality or a direct Windows
BCrypt claim. Missing/failed entropy returns Hardware Failure with no successful
fallback or partial data exposure. Native fixtures inject test bytes and failure
to verify framing, command-credit return, reset and instance/profile isolation.
The old four profiles retain unsupported Rand behavior. Protocol fixtures are
fixed; production Rand output is deliberately nondeterministic and never logged.

The new HIDS authentication-failure outcome (`0x05`) terminates its link and
emits Disconnection Complete with reason `0x05`, after Command Status and
Encryption Change. Common session cleanup runs even if the disconnect event
is masked. The distinct key-missing fixture (`0x06`) retains its separate
declared result. The previous profiles and manual-disconnect bytes are unchanged.

The new HIDS profile also supports Read Remote Version Information (`0x041d`,
Core Vol4 E7.1.23/7.7.12). It advertises Supported Commands octet2 bit7,
returns Command Status, then the maskable eight-parameter-byte event `0x0c`
with fixed synthetic peer version metadata. Unknown handles and invalid
parameters return Command Status errors without completion. The pinned NimBLE
central path requests remote features and remote version before publishing its
application CONNECT; fabricating that application callback is unnecessary.
The earlier provider's unsupported command is a demonstrated SDK boundary,
not proof that it was the only cause of the original guest timeout. Old four
profiles preserve their unsupported command and discovery bytes.

## Validation gates

HIDS accepts Set Controller To Host Flow Control before Host Buffer Size,
as used by the pinned NimBLE startup. Core HCI sections 7.3.38/39 require
buffer-size configuration before the first Host Number Of Completed Packets,
not before enabling flow control. Enabled HIDS output holds ACL packets until
that configuration arrives; command/event traffic remains available. Buffer
reconfiguration with outstanding host credits is rejected without changing
those credits. The four previously qualified profiles retain their existing
setup admission boundaries. This focused diagnostic contract does not change
SDK pool sizes, host/HAL ownership or security policy.

Fresh finite proposals bind source, toolchain, argv, input/product/image/ROM
pins and isolated outputs. Old grants and the paused SDK proposal are not
reused. Retain first unexpected failures and collect before/after pins and
natural Job closure. Required stages are strict ordinary/NDEBUG keyboard,
profile and new HIDS native suites; a separate QEMU candidate; real UART2/QMP
HIDS and unchanged Classic90-packet/23-report controls; affected ESP32/C3/S3
and peripheral regressions; and an actual ordinary-ROM/MTD firmware guest.
The official esp_hid_host BLE witness is distinct from current-firmware guest
qualification. Neither native/qtest transcripts nor compile-only evidence
substitute for those guests. No automatic merge, push or install is selected.

Normative basis: [Core HCI](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host-controller-interface/host-controller-interface-functional-specification.html),
[ATT](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host/attribute-protocol--att-.html),
[HIDS1.0 and mandatory errata](https://www.bluetooth.com/specifications/specs/human-interface-device-service-1-0/),
[official rendered HIDS](https://www.bluetooth.com/specifications/specs/html/?src=hids_v1-0_1765320236%2FHIDS_v1.0%2Fout%2Fen%2Findex-en.html)
sections2.4–2.11, [HOGP](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/HOGP_v1.0/out/en/index-en.html)
sections3/4/6 and the actual pinned NimBLE source. This diagnostic subset makes
no full Core/profile, SMP, cryptographic or RF interoperability claim.

## Collected native checkpoint (2026-12-28 UTC)

Implementation `5bbe63e7b576296ce420e7f15223beaab8ed19fb` passes strict
ordinary and NDEBUG keyboard 18/profile 15/HIDS 10 suites: 14401/5551/3756 guards
per mode and a 9936-byte native context. [local run identity omitted] also compiles the corrected
HIDS unit with the actual QEMU Windows headers/flags in syntax-only mode.
All 18829 inputs remain unchanged and the private Job closes naturally at zero.
The [aggregate receipt](validation/ble-keyboard-native-20261228.json) binds
sources, manifests, products, logs and exact case exits without raw input,
entropy, environment or session material.

[local run identity omitted] independently reproduced the forbidden Find By Type Value encryption
error; [local run identity omitted] proved its method-specific filter correction. [local run identity omitted] and
[local run identity omitted] were never run. The first full [local run identity omitted] stopped on the test helper's
Windows `send` macro collision; its original negative is retained. The focused
rename is covered by [local run identity omitted]. Native checks do not substitute for a successful
new QEMU provider, regressions, SDK image or ordinary-ROM/MTD guest result.

[local run identity omitted] independently reproduced the missing authentication-failure disconnect
in both modes. [local run identity omitted] proves the correction and masked-event state handling.
[local run identity omitted] independently reproduced the unsupported remote-version command in
both modes; [local run identity omitted] proves its standard event ordering, error/credit/mask/reset
semantics and old-profile isolation. Both original proof capsules are retained.
[local run identity omitted] independently reproduces both setup-order rejections in ordinary and
NDEBUG modes on unchanged old model bytes. [local run identity omitted] proves the HIDS-only
correction, held ACL output, one-credit release, pending-resize preservation,
reset and old-profile isolation. [local run identity omitted] and [local run identity omitted] remain separate compiled
Strict and Compatible fixtures; this native result does not qualify either
image's runtime input.
[local run identity omitted] successfully produced six binaries at its earlier source `03818b0d`,
but retains that known logical-state gap and is a limited compiled baseline.
The corrected provider has a separate source/archive and qualification gate.

[local run identity omitted] retained a compiler failure from the now-unused internal-controller
header; the reversible diagnostic export excludes it. [local run identity omitted] was never run.
[local run identity omitted] subsequently compiled the explicitly limited old-d44 Strict diagnostic
successfully. Its original secure-open port can leave pending open blocked;
that known lifetime limitation is retained and is not a successful negative gate.

[local run identity omitted] at `1b38e18a3d9d24d18148da1b1223a77969d92806` produced six candidate
products. All 71 functional invocations passed: six linked/backend tests,
46 ESP32/C3/S3/model/ISA/reset cases, nine core/peripheral controllers and ten
IO controllers. QEMU main independently rehashed products/inputs and confirmed
installed runtimes, rollback snapshots and consumer pins unchanged. This is
model/regression qualification; installed QEMU was not replaced.

The first actual ordinary-ROM/raw-MTD guest, [local run identity omitted], remains **negative**.
Official offline image assembly passed. The old-d44 Strict firmware reached
READY, discovered the synthetic peer and stayed CONNECTING with zero HID
reports. All 145 complete phase/error rows have error0 (not error5); the model
reported linked1/authenticated0/encrypted0/ACL0. No original security status or
emulator fault is inferred from those aggregate observations. The owner closed
at Job0 with unchanged inputs, but actual console EOF/natural child closure
were not proved. Its older controller omitted final Popen exit code and forced
cleanup metadata; those missing observations cannot be reconstructed.
[local run identity omitted]/02 remain never run and the original [local run identity omitted] evidence is immutable.

The diagnostic guest export now binds firmware
`73f363fc77f4444f5af191dbf1f4d0dd5a7b39f0`: its actual generation-bound open
lifecycle helper and security header accompany the exact generator. The named
diagnostic policy is explicitly **Strict**, with capacity16 discovery and the
real host/privacy/store paths retained. Only controller startup/header seams
are reversed; no completion callback is manufactured in this project. A scoped
PM_BLE log tag emits numeric connect/disconnect/security metadata only; other
runtime tags and raw HCI logging remain disabled. Query-numbered, line-complete
receipts and independent process/quit/socket/EOF collection belong to a fresh
guest gate. No weaker admission or previously collected guest result is
substituted by this preparation.

[local run identity omitted] at guest source `dccf108b692cc869cf475f63802706c2cfdc4322` has passed
the genuine target build, effective Strict/UART2/privacy/log configuration,
host-symbol and factory-partition checks. The app is 334640 bytes. All 50351
inputs and the complete SDK inventory remain unchanged; the assigned Job closed
naturally at zero. The [SDK aggregate](validation/ble-keyboard-sdk-20261228.json)
binds the actual source/configuration, seven independently rehashed products
and owner/result/log receipts. This is compile-only evidence.

[local run identity omitted] retained a launcher negative before configuration: relative plan arguments
resolved inside its child cwd. Fresh cases consume the exact absolute proposal
argv. [local run identity omitted] compiled but failed its effective-config guard because a derived
numeric log maximum did not select the SDK's INFO choice. [local run identity omitted] selects that
real Kconfig choice and verifies it immediately after reconfiguration, before
compiling. Neither earlier negative is discarded or reclassified as a guest run.

## Ordinary-ROM guest lifecycle checkpoint (2026-12-28 UTC)

[local run identity omitted] at `5bbe63e7b576296ce420e7f15223beaab8ed19fb` produces the separate
Xtensa/RISC-V candidates and linked tests. [local run identity omitted] uses the unchanged [local run identity omitted]
Strict image and the genuine NimBLE host, store, HID discovery and decoder.
It passes five initial input/held-state observations, remote-disconnect
clearing, a whole ordinary-ROM reboot, read-only exact public-record restore,
reconnection, press/release and local disconnect. Actual owned-pipe EOF,
QEMU exit0, joined reader, complete numbered receipts, all 65500 unchanged
inputs, full SDK inventory and natural Job0 are collected. The
[aggregate guest receipt](validation/ble-keyboard-guest-20261228.json) binds
the exact model, firmware, controller and pristine image without session data.

[local run identity omitted] passed the initial protocol/input observations but stays
collection-negative: Windows reset its TCP console rather than delivering
an empty-read EOF after successful QMP quit. Its original result is retained.
The new test explicitly uses the documented stdio backend for UART0; UART2,
SDK/HAL and security checks are unchanged. It does not relabel a reset as EOF.
This restored-store fixture proves host admission and synthetic input only,
without first-pair SMP, cipher, RF or full-game qualification.

The separate [local run identity omitted] image binds immutable firmware
`fdf1de5e394df60f8323868c817f115116d3748c` and its named Compatible policy.
[local run identity omitted] passes the same matching-store lifecycle/reset/reconnect witness.
[local run identity omitted] separately passes initial input/held-state clearing with an auth0,
encrypted, genuinely restored bonded keysize16 record. It performs no reset
or authenticated-fixture restoration. These cases preserve the real policy
predicate and standard store; neither synthesizes host admission or proves
that a valid shorter legacy bond was exercised. Both collect actual EOF,
child0, joined readers, unchanged 65502 inputs/full SDK inventory and Job0.

[local run identity omitted] passes the four Strict rejection controls: absent record, wrong
public fixture, auth0 and the deliberately inconsistent SC/keysize15 record.
[local run identity omitted] passes Compatible missing/wrong-record rejection. Every rejected case
retains zero reports and held state, denies injection and collects actual
EOF/child0/join with unchanged inputs and natural Job0. The five collected
guest capsules contain nine fresh-store cases in total. Valid shorter legacy
bonds remain outside this fixture corpus.

The [runtime aggregate](validation/ble-keyboard-runtime-20261228.json) binds
71 accepted logical selections: three linked unit suites, unchanged Classic
and four-profile controls, one HIDS UART2 controller with three subcases,
46 ESP32/C3/S3/model/ISA/
reset checks, nine core/peripheral and ten I/O controllers. There were 72
actual invocations: the first new flow test incorrectly requested live-link
cleanup after reset. Its original negative is retained; a one-line controller
oracle correction and fresh HIDS-only follow-up pass without rebuilding or
changing the model. Installed and consumer runtimes were not replaced.

## Main integration (2026-12-28)

The sanitized source snapshot passed a fresh Windows build of both target systems, the three native Bluetooth suites and the ESP QTest driver. The [numeric integration result](validation/bluetooth-main-integration-20261228.json) records 71 accepted logical selections across 72 regression attempts and one ordinary-ROM/raw-MTD genuine NimBLE Strict matching-fixture guest. The guest covers HIDS input, held-input clearing, reset, persistent-store reconnect and input/release after reconnect. Accepted cases passed their input guards and natural process/EOF collection. The initial temporary-socket launch failure and its missing post-cleanup driver terminal remain recorded separately; only unfinished tests were run after shortening the temporary path.

This qualifies the declared synthetic host-admission scope on Windows. Full-game memory sufficiency, first pairing, SMP, cipher and radio interoperability remain separate. No installed runtime was replaced.
