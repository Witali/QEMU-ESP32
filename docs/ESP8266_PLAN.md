# ESP8266 application bring-up plan

Updated 1 January 2027 after the SDK digital-RX software-word qualification.

The official station continuation is **resumed by the active goal continuation**.
The [saved repository-review plan](ESP8266_REPOSITORY_REVIEW_PLAN.md) defines
the next source/license/register pass and finite validation gates. Resume only
under the fresh source/product-bound workflow; earlier qualification stays attached
to its original products.

The [current RX qualification](validation/esp8266-dig-rx-control.json) passes
84 C cases and the complete 25-row graph, including byte-identical SDK
save/restore leaf execution. Full Hello World retains eleven +/-2% virtual
delays and normal ROM restart. The [independent RX subset](ESP8266_DIG_RX_CONTROL.md)
preserves defaults and makes no receiver/RF/clock/IRQ claim. The default
station owner-negative is retained; a separate file-only event assessment
proves its actual clean guest diagnostic without replay or counter fabrication.

With explicit RX inputs, an initial host1 completion precedes an accepted RX
write. The next actual panic is a different tuple at `0x60000d04`: host1,
block `0x62`, register 1, PC `0x4010481a`, joined from the first-panic SDK store.
Its generic access key is absent. Establish this later tuple/caller next,
preserving the host1 byte-bank allowlist until its extension is qualified.
Networking, broader analog effects and our exact yoRadio handoff remain open.

The [preceding host1 qualification](validation/esp8266-rf-i2c-host1.json) passes
81 C cases, the composed eighteen preceding controllers, retained ROM component,
five startup rejections and full Hello World with eleven +/-2% virtual delays
and normal restart. The [default-off host1 subset](ESP8266_RF_I2C_HOST1.md) uses
separate state for block `0x62` registers 0/4/10/11; byte storage, zero reset
and 1 us completion remain our approximation. The actual station completes its
initial host1 operation and reaches read32 `0x60009a2c`, PC `0x40258c8d` in
`stop_dig_rx`. Host1 off retains PC `0x4010481a` with generic access absent.
The first fixture failure and thin manifest-preflight failure remain negative;
the corrected Ctest is a separate actual producer with unchanged emulator.
All positive owners close naturally; no installed runtime or firmware changed.

At that checkpoint, the next task was that receiver-control word's SDK/ROM access/RMW and an
appropriately bounded physical reference. A separate family/port identification
is not analog/clock/reset evidence. Preserve existing host0/2/4 state/latency,
all earlier negatives and the remaining network/yoRadio gates.

The preceding [synthetic PBUS qualification](validation/esp8266-pbus-transfer.json)
passes 78 C cases, eighteen preceding compatibility controllers, an actual-ROM
component controller, five startup rejection rows and 41 ordinary/41 optimized
pure controls. Full Hello World completes eleven +/-2% virtual delays and
normal restart. The [default-off transfer subset](ESP8266_PBUS_TRANSFER.md)
declares write-to-window mirroring and zero wire latency as model assumptions;
physical calibration/readiness is not qualified. Transfer off retains panic
PC `0x402560c6`; transfer on with five zero words reaches SDK internal-I2C
write32 `0x60000d04`, PC `0x4010481a`, host 1/block `0x62`/register 0. Both
generic access fields are absent; the latter is joined from the first panic
registers and exact store instruction. All owned cases close naturally, with
no board or installed-runtime change. Broader PBUS/RF effects, station
networking and yoRadio remain open.

At that checkpoint the next finite stage was odd-host I2C without aliasing existing
SAR model slots for ROM hosts 0/2/4. Preserve their banks, busy/error/reset
and clock contracts. The earlier mode-only 75-test qualification and its
frozen advisory count66 remain historical; the new case's advisory and actual
TAP both require78.

The [preceding MAC/PHY qualification](validation/esp8266-macphy-control.json)
passes 72 C tests, eighteen compatibility controllers and complete Hello World
with eleven +/-2% virtual delays, two ROM entries and two greetings. The new
[independent default-off word](ESP8266_MAC_PHY_CONTROL.md) accepts the exact
SDK bit1 clear/idempotence and restores its declared synthetic input on reset.
With input `0`, station reaches a 32-bit read at `0x60000594`, PC `0x40256d61`;
with this profile disabled, `0x3ff20c70` remains. This is a software readback
approximation, not qualified RF behavior. All finite owners closed naturally;
no physical or installed-runtime change occurred. PBUS command behavior,
station initialization, network traffic and the exact yoRadio run remain open.

The [preceding RF-init field qualification](validation/esp8266-rf-init-field.json)
passes 70 C tests, eighteen compatibility controllers and complete Hello World
with eleven +/-2% virtual delays, two ordered ROM entries and two greetings.
The [0x60000598 approximation](ESP8266_RF_INIT_FIELD.md) accepts the exact SDK
RMW/idempotence and restores its configured synthetic input on reset. Input
`0` advances station to a read at `0x3ff20c70`, PC `0x40257d24`; disabling it
retains `0x60000598`. The next register contract and Wi-Fi initialization and
networking remain open. No physical or installed-runtime change occurred;
all finite cases are naturally closed.

The [preceding PBUS qualification](validation/esp8266-pbus-word.json) passes
68 C tests, eighteen compatibility controllers and complete Hello World
with eleven +/-2% virtual delays and normal ROM restart. The independent
[0x600005a0 profile](ESP8266_PBUS_WORD.md) is explicitly our software-latch
approximation and preserves the ROM-polled bit31. Its supplied input `0`
advances station startup to a read at `0x60000598`, PC `0x40257d0e`; ordinary
disabled-profile behavior remains at `0x600005a0`. The next register contract,
station initialization and network frontend/association/DHCP/packets remain
open. The [commented ROM comparison](ROM_COMPARISON.md) is retained for the next
source-bound step. No new physical test or installed runtime change occurred.

The historical [SAR qualification](validation/esp8266-sar-station-20261230.json) uses a
fresh full build after the main Wi-Fi security update. All sixteen compatibility
controllers pass, including 59 ESP8266 C tests and four C2/C3 loopback receive
tests. A fresh complete Hello World cycle passes eleven +/-2% virtual delays
and normal restart. The both-opt-in SAR latch now admits the observed bit-0
sequence; this is explicitly our approximation, not EVM measurement behavior.
The station diagnostic collects cleanly and reaches a 32-bit read at
`0x60009800`, PC `0x40104c03` in `phy_get_bb_evm +0x4b`. Station initialization
and networking remain unqualified at that historical source. The later
[explicit BB sample input](ESP8266_PHY_SAMPLE.md) now passes 61 C tests, sixteen
compatibility controllers and another full Hello World +/-2% cycle. Without the
option, the station retains `0x60009800`; with supplied synthetic value `0`, it
reaches a read at `0x60009b00`, PC `0x4025a21a`, `ant_switch_init +0x76`.
Physical sample meaning and station/network acceptance remain open. Earlier
negatives and collection/setup failures stay immutable. No installed runtime
was replaced.

The subsequent [antenna-startup qualification](ESP8266_ANT_INIT.md) passes
63 C tests, sixteen compatibility controllers and a complete +/-2% Hello
World restart cycle. With fixed synthetic sample `0` and the new independent,
default-off profile, the station reaches a read at `0x600005e8`, PC `0x40257c8b`
in `chip_v6_rf_init +0x43`. Without the profile, both prior boundaries remain.
The three words are explicitly our readback approximation; physical RF/CCA
semantics, station initialization and connectivity remain unqualified.

**Historical technical debt (28 December checkpoint):** the
collected host-paced stock-SDK delay mismatch under the original one-second
plus/minus 30 ms criterion remains historical evidence. The later deterministic
virtual-time correction below does not qualify host pacing or silicon timing.
At that checkpoint normal application reset was unresolved and full Hello World
was not accepted. The later qualified restart below supersedes that status;
yoRadio and physical timing remain open, with installed runtimes unchanged.

The [active detailed roadmap](ESP8266_APPLICATION_ROADMAP.md) preserves the full
Hello World to yoRadio objective, defines per-stage evidence and selects +/-2%
for fresh corrected one-second delay tests. The historical +/-3% negative and
published +/-10% reassessment below remain unchanged. Current source work and
new finite cases do not silently reuse the old withdrawn diagnostic.

The [fresh +/-2% SDK timing check](validation/esp8266-sdk-hello-2pct-20261229.json)
now passes all eleven delays at 0.999600..1.000228 s using explicit deterministic
virtual time and accepted UART LF timestamps. The timing correction did not
rescale a clock. The later private restart controls and shared Xtensa watchpoint
correction now pass the
[complete SDK cycle](validation/esp8266-sdk-restart-20261229.json), including
normal ROM re-entry and a second greeting. Source `bd6b73e239` passes 57 C tests,
58 CPU cases/61 passes and fresh fourteen-controller compatibility. Explicit
approximations and deterministic virtual-time limits remain; see
[the restart contract](ESP8266_RESTART.md). No installed runtime was replaced.

## Historical timing-diagnosis pause checkpoint

The human paused the excess-delay diagnosis after the model and ESP8266-only
+/-10% policy were published on main. The
[exact resume checkpoint](ESP8266_DELAY_DIAGNOSIS.md) distinguishes confirmed
CCOUNT/WDEV source facts from the unproved sleep/IRQ-lateness hypothesis.
The prepared paired diagnostic was never launched and is withdrawn; all
actors were closed. The human explicitly resumed timer diagnosis on 29 December
2026; the old prepared case remains withdrawn and never run. At that historical
checkpoint calibration and normal SDK reset remained open.

## Historical initial main integration qualification

The published integration checkpoint used an **ESP8266 application-delay
tolerance of +/-10%**.
All eleven saved brackets pass the
[separate reassessment](validation/esp8266-delay-policy-20261228.json).
The strict +/-3% witness below is historical and stays immutable. This policy
changes no clock/counter implementation, other-model tolerance or exact timer
unit check. Calibration remains explicit future technical debt; normal SDK
application reset and full Hello World/yoRadio acceptance remain open.

Candidate code `2ed030225d880f0ab5f786474ce50ce027170920`, based on main
`01e54b88f8`, has now built both system emulators and all four test executables.
The [fresh integration qualification](ESP8266_INTEGRATION_QUALIFICATION.md)
passes all fourteen functional controllers for ESP8266, ESP32, ESP32-C3 and
ESP32-S3, including 52 ESP8266 C tests and the 252-transfer SPI matrix. All
input guards remain unchanged and every Job collected naturally at zero.

The retained strict stock SDK cycle is still **negative**: one greeting and complete
countdown, but all eleven one-second delay brackets exceed the fixed +/-30 ms
criterion. Their aggregate observed bounds are 1,038,521..1,097,151 us. Normal
application restart is unconfirmed; the first invalid read remains DPORT
`0x3ff00018`, PC `0x401049e9`. The guest was closed through QMP normally;
there was no patched code, injected host reset or changed tolerance. The
[collected report](validation/esp8266-current-main-integration-20261228.json)
separates component compatibility from this incomplete application goal.

The main owner reports model integration published at `f9ff025b2f`; the
ESP8266-only delay policy is a follow-up. Installed and consumer-pinned
runtimes have not been replaced; full SDK Hello World and yoRadio acceptance
remain open.

## Retained-base and physical-reference checkpoint

Selected source snapshot `80403e46796f4c331092dec2934a4bf1e3cc2bdd` contains
the private UART timestamp model implementation `4924611f72` and its test-only
Windows line-ending correction. The [retained-base qualification](validation/esp8266-uart-diagnostics-qualification-20261228.json)
passes **52 C tests, 252 SPI transfers, seventeen controller cases and actual
masked NMI/W1C/RFI3**. All previous 51 cases remain unchanged. The new property
defaults to false; no shared clock, existing-chip source or tolerance changes.

The [physical mask-ROM reference](validation/esp8266-physical-rom-identity-20261228.json)
now matches the existing project ROM byte for byte in two full independent
64 KiB reads. The [unchanged physical SDK example](validation/esp8266-physical-sdk-hello-20261228.json)
prints two greetings, the full 10..0 countdown and restarts itself. Eleven
UART-observed delays range from about 0.990 to 1.001 s within the fixed +/-30 ms
criterion. The initial console mismatch was in the capture configuration:
the SDK uses 74880 baud. Corrected capture required no new firmware write.

Private capture/backup contents, NOR status, device identifiers, payload paths
and per-run/backup fingerprints are excluded from this source projection and
its public summaries. Original evidence/history stays local. A complete
verified 4 MiB original flash backup remains read-only at the human-approved
location; the physical board currently runs the test SDK image.

The [physical/QEMU comparison](validation/esp8266-sdk-physical-comparison-20261228.json)
does **not** accept full QEMU HelloWorld. Its retained fixed-icount/sleep-on
case prints one greeting and all countdown/restart text but exceeds the fixed
delay tolerance and first faults on DPORT `0x3ff00018`, PC `0x401049e9`,
`clockgate_watchdog` +0x9. A later watchdog reboot is not application-reset
acceptance. Physical host UART time and QEMU WDEV virtual time differ; NVS
preparation also differs. Cold-boot, instruction-cycle, pin and RF equivalence
are not claimed. RTC/I2C policies remain explicitly approximate and opt-in.

## Next finite steps

1. Completed: the private DPORT/WDT/RTC/SAR chain and shared masked-watchpoint
   correction qualify a complete unchanged Hello World cycle and second greeting.
   Preserve its +/-2% deterministic virtual-delay and actual ROM-entry gates.
2. Keep host-paced waiting/audio synchronization and physical-clock calibration
   separate from that virtual-time correction; the original sleep-on negative
   remains evidence, not an accepted silicon-timing result.
3. Establish the actual `ant_switch_init` read contract at `0x60009b00` and
   continue with official SDK examples. The synthetic BB input is a declared
   software abstraction; it does not establish physical capture semantics.
   Driver startup is not association/DHCP acceptance, and the ESP8266 network
   frontend remains unimplemented.
4. Freeze and run our actual ESP8266 yoRadio with its selected network/audio
   configuration. Preserve all existing models, consumers and historical results.

The [detailed roadmap](ESP8266_APPLICATION_ROADMAP.md) defines the implementation
sequence, selected official examples, exit criteria and final completion audit.

The older records below preserve their actual source-bound negatives and
limits. No historical unreached-greeting statement replaces this checkpoint.

## Historical prepared-RTC checkpoint

Qualified source `5a1cb285d2d7d8eb98b6f8497c7ce0091d927298` combines the
private internal-analog-I2C transport and explicitly approximate prepared RTC
comparator. [Build01](validation/esp8266-rtc-prepared-build01-20261228.json)
passed five sequential commands with one compiler and no warnings.
[Smoke01](validation/esp8266-rtc-prepared-smoke01-20261228.json) passed 46 C
tests, 252 retained SPI reads and seventeen controller cases. All immutable
pins remained unchanged, every Job closed naturally without cleanup, and no
actor remains. Strict defaults and installed/consumer runtimes are unchanged.

Source `22786a5a4b` first qualified the bounded I2C byte transport. Trace24's
short host window ended before it; Trace25 completed eleven transactions but
waited on the three-tick alarm. Trace26 proved target 3464 had passed at
counter 19630. Our opt-in latch correction preserves a real equality event
during preparation and still runs the sampled recovery delay; it is not
verified silicon behavior or a forced-ready response.

[Trace27](validation/esp8266-rom-trace27-20261228.json) passed that stage and
hit the readonly page-program policy. Trace28's private writable copy remained
unchanged in its one-second window. The separately frozen two-second
[Trace29](validation/esp8266-rom-trace29-20261228.json) changed only NVS sector
`0x9000` in a fresh output copy; the original SDK04 image stayed immutable.
It first faults reading `0x3ff21014`, PC `0x40102b55`, exactly bound to
`wDev_MacTimSetFunc` +0x9. The greeting, complete NVS/backup-MAC initialization,
countdown, guest application restart and yoRadio remain unverified.

Next finite step: inspect this actual WDEV timer helper, its literal/register
accesses, callers and official headers. Derive only the necessary per-chip
contract, document any further authorized approximation, add meaningful timer/
IRQ/reset tests and qualify another isolated candidate. Do not infer behavior
from an ESP32 register name or from this function's name alone. Keep prepared
events, strict/default cases, prior negatives and full closure evidence. Later
SDK runs use a new private writable output copy each time, without seeding NVS
or changing ROM/SDK calls. Before integration, review the exact shared scope
and run the required affected ESP32/C3/S3 regressions; no main integration or
runtime promotion is implied by this topic checkpoint.

Resource note at that historical checkpoint: root had reserved a physical CYD Bluetooth
keyboard test. All ESP8266 actors are collected; hold new optional compiler/
VM starts until root reports that window closed. Read-only source preparation
and saving/publishing this authorized task branch do not claim device access.

## Previous GPIO-wake checkpoint

Previously qualified source `70609b9402a026da096b42c2c921d9c563abff23` adds the documented
GPIO0..15 low/high wake source and known approximate RTC reset-tail profiles.
[Build01](validation/esp8266-rtc-gpio-wake-build01-20261228.json) passed six
sequential direct commands with one compiler and no warnings.
[Smoke01](validation/esp8266-rtc-gpio-wake-smoke01-20261228.json) passed all
39 C tests, 252 retained SPI reads and seventeen controller cases. GPIO
level/mask/cause/arbitration, retained recovery and sampled analog profiles
are covered. All pins stayed unchanged, every Job closed naturally without
cleanup and no actor remains. Physical low-power/RF behavior is not claimed.

[Trace23](validation/esp8266-rom-trace23-20261228.json) traverses the known
RTC reset helper, GPIO wake selection and two timed recoveries: 1613 to 1913
(300 ticks), then 2913 to 3469 (556 ticks). GPIO pad events remain component
tests; the actual SDK only selected that source. The next first fault is a
read at 0x60000d40, PC 0x40229616, `rtc_init_clk` +0x2a. The exact linked helper
then computes `(word & ~0x0c) | 8` and calls `change_bbpll160_sleep`. Review
that SAR/internal-I2C clock control and its subsequent accesses next, preserve
the strict default and explicit approximation boundaries, and qualify another
finite isolated candidate. NVS/first greeting/countdown/application restart,
yoRadio and other-model integration remain open. Do not prepare a writable
SDK case until its actual storage dependency is reached; preserve SDK04.

## Earlier RTC approximation checkpoints

Latest source `c79c8faa8f0057274220430aa202921d2ccb9552` extends the same
explicit approximation to known 0x700/70c/710 profiles, sampled restoration
timing and the observed zero 0x7a8 profile. [Build01](validation/esp8266-rtc-clock-approx-build01-20261228.json)
and [Smoke01](validation/esp8266-rtc-clock-approx-smoke01-20261228.json) passed:
five sequential compiler/link commands, 35 C tests, 252 retained SPI reads
and seventeen controller cases. All pins stayed unchanged and all Jobs
closed naturally without cleanup. No actor remains.

[Trace22](validation/esp8266-rom-trace22-20261228.json) now observes the actual
SDK RTC comparator at counter 1606 and completion of its configured 300-tick
approximate restoration at 1906. The helper then continues and first rejects
write 4 to 0x60000718, PC 0x4022824b, linked
`sleep_reset_analog_rtcreg_8266` +0x77. First greeting remains absent. Next
implement the documented GPIO wake selection and a real virtual event source,
with mask/cause/cancel/clock-restoration tests, before the remaining RTC
power/pad initialization. Keep all hypothetical fields explicitly labeled,
the strict default and old evidence. NVS/service startup, countdown/application
restart, yoRadio and other-model integration gates remain unchanged.

Source `89499ad4e28eaab083f449d2984ae5b971f94d1a` is now compiled and tested:
[Build01](validation/esp8266-rtc-power-approx-build01-20261228.json) and
[Smoke01](validation/esp8266-rtc-power-approx-smoke01-20261228.json) passed
five direct compiler/link commands, 33 C tests, 252 SPI reads and seventeen
controller cases. All pins remained unchanged, every Job closed naturally
without cleanup, and no actor remains.

[Trace21](validation/esp8266-rom-trace21-20261228.json) selects the approximation
explicitly and passes 0x740/744 preparation. Its next first write fault is
0x60000700 at PC0x40228166, `sleep_opt_bb_on_8266` +0x2e in the actual linked
SDK ELF. The timed approximate power transition remains component-qualified
only: the SDK stops before requesting it. First greeting, real SDK NVS/service
startup, countdown/application restart and yoRadio remain open. Next inspect
the 0x700 power profile and following 0x70c/710 clock/wait fields, then extend
only the explicitly approximate private model with comments and finite tests.
Retain all strict/default cases and prior traces; do not infer full deep sleep
or analog/clock silicon behavior from the accepted preparation writes.

The human has now explicitly authorized an approximate interpretation of the
unknown power profiles, documented as our model rather than silicon behavior.
An opt-in `rtc-power-approx` candidate implements 0x740/744 profile preparation,
sampling on a timed request, abstract analog/baseband domain outputs and
restoration on real comparator expiry or cancellation. Source comments state
the assumptions. Its strict-default, invalid-write, retention, request/cancel
and virtual-time checks and the unmodified SDK trace are now collected above.
Continue from the new 0x700 boundary, preserving all existing regressions.
This permission does not turn prior research into a hardware specification
or qualify other power words, full deep sleep, Hello World or yoRadio.

The first RTC fault at `0x60000740` persists in collected Trace18, Trace19 and
Trace20. The latest read-only SDK archive/disassembly audit establishes more
write values but no independent power/clock field contract. Normal startup
writes zero to `0x740/744`; `system_deep_sleep_instant` writes `0xffffffff`
and `0x20`. Debug archives add no field types. The RTOS timing source uses
`CCOUNT` and FreeRTOS; FRC2 is not a remedy for this startup fault.

### Historical strict-mode dependency

Before approximation was authorized, silicon-based qualification depended on
an authoritative RTC description or
sufficient separately authorized observations from an owned ESP8266. Board
availability is being clarified; no physical access is authorized by that
question. A reset dump alone does not establish register effects. Preserve
the strict unknown-register boundary, unchanged SDK/ROM inputs, all collected
evidence and existing runtimes while this dependency is unresolved.

Resume by binding that evidence to a finite register/clock/IRQ contract, then
implement and test the private model. Exercise actual SDK NVS on a fresh
writable output image, ordinary watchdog/service startup, first greeting,
all eleven delayed countdown lines and guest application restart. Only then
proceed to the separately frozen yoRadio input and compatibility gates.
[The exact contract audit](validation/esp8266-rtc-contract-blocker-20261227.json)
records the missing acceptance results and three successive qualified traces.
This documentation checkpoint starts no compiler, VM or physical actor.

## Latest collected RTC GPIO16 checkpoint

Source `79adac8c62449f4d904fe195da06140bc2eff24d` adds documented manual
GPIO16 behavior within the private always-on RTC. Five sequential compiler/
link commands passed. [Smoke01](validation/esp8266-rtc-gpio-smoke01-20261227.json)
passed 31 C tests, 252 retained SPI reads and all seventeen controller cases,
including digital/watchdog GPIO16 retention. All pins stayed unchanged and
Jobs closed naturally without cleanup. No actor remains.

[Trace20](validation/esp8266-rom-trace20-20261227.json) still first rejects
RTC740, with real SDK panic-watchdog return through ROM cause4. The new
GPIO16 startup portion remains unvisited. The additional SDK archive/SVD
review establishes no740/744 bit contract. The
[full RTC startup-write map](ESP8266_RTC_BRINGUP.md) records later power,
GPIO-wake selection and pad boundaries; retain their unknown status rather
than assuming only one register remains. Continue source/behavior diagnosis
of those required gates, then actual writable SDK NVS/task-watchdog startup,
first greeting, delays and application restart. Full yoRadio, other-model
integration and runtime-promotion requirements remain unchanged.

## Latest collected watchdog checkpoint

Emulator source `1954369c136c815d62d3d8878874905fe295406d` supplies the
official SDK mode0 two-stage watchdog. Test correction
`65d064b52404e78c677aacd078d9c35e3829920b` isolates rate-limited QMP policy
events in fresh sequential VMs. [Smoke02](validation/esp8266-wdt-smoke02-20261227.json)
passed thirty C tests, 252 SPI transfers and all seventeen controller cases,
including actual LX106 IRQ8 delivery, acknowledgement and RFE. Both compiler
cases passed; all inputs stayed unchanged. The first Smoke01 timeout needed
bounded Job cleanup and is retained separately; all actors are collected.

[Trace19](validation/esp8266-rom-trace19-20261227.json) still first faults at
RTC `0x60000740`, but genuine SDK panic recovery now resets through ROM with
hardware cause4. This does not qualify the later application `esp_restart()`.
The additional public/disassembly review does not establish the RTC power
bit contract, so no invented ready state or broad register storage was added.
Resume with that contract, then actual NVS/task-watchdog initialization on a
fresh writable SDK04 output copy. The flash and watchdog components are
qualified foundations; ordinary SDK startup, first greeting, all delays,
guest application restart, yoRadio and other-model integration remain open.

## Latest collected writable-flash checkpoint

ESP8266 emulator source `5385a7ea111ac16274c8f8656350e0e371609bd4` implements
opt-in writable NOR/cache coherence, retaining the readonly default. Test
correction `3cfc50711b31109b95b3a8e81311659379c68642` fixes a signed expected-word
comparison; the first negative is preserved. Both bounded compiler cases
passed. [Smoke02](validation/esp8266-flash-write-smoke02-20261227.json) passed
28 C tests, the retained 252-transfer read matrix and all sixteen controller
cases. A real LX106 guest programmed code and observed 7/7/3 before program,
before flush and after its own cache flush; the exact persistent image passed.
No shared chip/CPU/NOR implementation or installed runtime was changed.

[Trace18](validation/esp8266-rom-trace18-20261227.json) retains the default SDK
startup progress and first RTC power-configuration fault `0x60000740` at
`0x4022814b`. All actors and pins are collected; no compiler/VM remains.
Resume with source/specification review of that RTC/analog contract. Then
exercise actual SDK NVS on a fresh writable output copy, preserving the SDK04
image, and implement/qualify the enabled watchdog and remaining startup
interfaces. The flash component pass does not qualify NVS, write latency or
power-fail behavior. First greeting, all delayed countdown lines and actual
guest restart remain open; keep the status checklist current and retain all
yoRadio/compatibility gates below.

## Active collected DPORT checkpoint

The human explicitly resumed this work. The previously frozen DPORT Build01
has now run after fresh resource, pin and output checks. Source `b92ed96f6d`
compiled without warnings; [Build01](validation/esp8266-dport-build01-20261227.json)
and [Smoke01](validation/esp8266-dport-smoke01-20261227.json) passed all
twenty-three C tests and thirteen controller cases, including the existing
252-transfer SPI matrix. Complete pins stayed unchanged and both Jobs closed
naturally with zero remaining processes.

[Trace15](validation/esp8266-rom-trace15-20261227.json) passes the DPORT fault,
delivers the real FreeRTOS software interrupt7 and reaches `user_init_entry`.
The next first fault is a write of `0xffffffff` to RTC interrupt clear
`0x60000724`, PC `0x402281e3` in `sleep_reset_analog_rtcreg_8266`, called by
`rtc_init` during `esp_phy_init_clk`. The later watchdog read at `0x60000900`
is a secondary panic/restart fault. Hello World has not printed yet. Next:
review RTC interrupt semantics, implement a justified per-instance subset,
test pending/mask/acknowledgement/reset and repeat the stock SDK trace.
Keep all later Hello World, yoRadio and compatibility gates below active.

## Collected RTC interrupt checkpoint and next boundary

Source `39c07595b73dd624ed0871aeca1f83710eb12980` corrects the RTC header's
interrupt bindings against actual retained-ROM instructions, with a source
comment explaining the reversal in community labels. ENABLE/CLEAR/STATUS are
`0x60000720/724/728`. [RTC IRQ Build01](validation/esp8266-rtc-irq-build01-20261227.json)
and [Smoke01](validation/esp8266-rtc-irq-smoke01-20261227.json) passed without
warnings: twenty-four C tests, the 252-transfer SPI matrix and all thirteen
controller cases. All 33 local/20,637 external compiler pins and all functional
pins stayed unchanged; every Job closed naturally without cleanup.

[Trace16](validation/esp8266-rom-trace16-20261227.json) passes the RTC clear
write and advances to `sleep_opt_bb_on_8266`. Its first unsupported write is
zero to `0x60000740`, PC `0x4022814b`; the following instruction would write
another word at `0x60000744`. Disassembly and actual ELF literal words bind
these addresses. Their complete behavior is not established. Review the
RTC sleep/baseband configuration contract next; do not acknowledge unknown
analog writes or synthesize ready events merely to bypass initialization.
The watchdog read remains a secondary panic fault. Full Hello World/countdown/
restart, production RTC events and existing-model integration regressions
remain open. The corrected bindings and model policies are covered by tests;
the provisional raw-status/pulse/reset behavior is not a silicon qualification.

## Collected RTC timing foundation

Source `e9488f20021f94f8d99bf24e71ff1257d7fe2153` supplies the real virtual
counter, absolute alarm and timer-only wake event needed by the observed
SDK initialization sequence. [Build01](validation/esp8266-rtc-timer-build01-20261227.json)
and [Smoke01](validation/esp8266-rtc-timer-smoke01-20261227.json) passed
twenty-six C tests/all thirteen controller cases with unchanged pins and
natural final Job zero. This is not full SoC light/deep sleep or analog-domain
support. [Trace17](validation/esp8266-rom-trace17-20261227.json) retains the
actual first `0x60000740` fault and previous five-segment/FreeRTOS progress.

The human requested tracking remaining work. Keep the
[Hello World status checklist](ESP8266_HELLO_WORLD_STATUS.md) tied to exact
source/trace evidence. It additionally identifies required NVS program/erase
and coherent flash-cache behavior during backup-MAC initialization, and real
watchdog registers used before `app_main`. The writable component foundation
is now qualified above; actual SDK NVS use and the watchdog remain open.
This is not a claim that the current RTC fault is the last missing register. The
first greeting, full delay sequence and actual guest restart are separate
acceptance milestones. Do not estimate completion percentage from test count
or from the number of C calls still on the startup path.

## Historical paused DPORT checkpoint

New direct human priority pauses implementation, research, compilers and
guests for the physical Bluetooth-keyboard task. Source
`b92ed96f6d82f46f89a0245d0d55a7d667a130d7` prepares DPORT NMI/WDEV/edge
gates, per-instance CPU clock selection and three additional tests. It is
**uncompiled and unrun**. The frozen five-command one-compiler capsule
`.build/esp8266-dport-build01` was prepared but never launched; its outputs
are empty. No compiler/VM/preparation actor remains.

[Exact checkpoint](validation/esp8266-dport-checkpoint-20261227.json) binds
manifest `96ce0515bf93dff00a73bcd353b5f98c21d1bb894238ff54adbb71123db34465`,
owner/worker/commands, 41 local and 20,593 external pins. Trace14 used the
previous qualified emulator and naturally collected the original exception
PC `0x40100998`, mapped to `vPortETSIntrLock`, `port.c:298`. Latest actual
qualification remains twenty C tests/252 SPI transfers/thirteen controller
cases; the three DPORT tests and real handler delivery have not passed.

Resume first with the exact prepared build after explicit resumption and
fresh resource/pin/output checks and notification. Then run twenty-three
C tests/the thirteen controller cases and a fresh stock SDK trace. Do not
claim Hello World, countdown/restart or other-model integration qualification
from the prepared source. Keep the application goals below unchanged.

## Objective and ownership

Run the unchanged official ESP8266 RTOS SDK Hello World through real
ROM/SDK/FreeRTOS startup, UART, delays and guest-requested restart. Then run
our ESP8266 yoRadio firmware on the same QEMU chip model and qualify its
actual application behavior. Preserve every existing chip model, including
ESP32, ESP32-C3 and ESP32-S3.

Implementation stays in `codex/esp8266-bringup`, worktree
`.worktree/esp8266-bringup`, based on
`e6f1dbf7f436b0249108d4bf2fa00f5131e57974`. Keep the existing QEMU target,
device, build, test and documentation structure. Main/catalog/integration
remain with the main owner. Firmware and physical-resource ownership stay
separate; this task has no COM/board/radio authority. Do not replace installed
or consumer-pinned runtimes as part of bring-up.

## Collected checkpoint

| Item | Actual evidence and limit |
| --- | --- |
| Retained RTC storage | Source `f2c56840d171d2fabde6a8597365f25a0026ba5d`; all system/user words, reset retention and fresh-instance isolation passed. |
| Cache/IRAM allocation | Source `15aa29fa3c55330268b22bbc1485a70d7763ab40`; flush handshake, cache bit26, allocation register and two real 16-KiB IRAM banks. Reset remains the documented 32-KiB IRAM bootstrap policy. |
| SPI status/read correction | Source `8f5668e2693d8f0d12ba032b6936f4c4e2900ba2`; the real ROM's two-byte status write now sets SR2.QE through the unchanged NOR device. |
| Build and regressions | [SPI Build01](validation/esp8266-spi-status-build01-20261227.json) and [Smoke01](validation/esp8266-spi-status-smoke01-20261227.json): no warnings, twenty C qtests/all thirteen controller cases passed, including the 252-transfer SPI read matrix, complete unchanged pins and natural final Job zero. |
| Stock SDK execution | [Trace13](validation/esp8266-rom-trace13-20261227.json): the real loader accepts the QIO app header, loads all five segments and enters application startup. The next first missing access is DPORT `0x3ff00000`; no Hello World greeting yet. |
| Immutable inputs | Official SDK v3.4 `89a3f254b63819035f65d9c5dcdae8864f1a6a8a`; retained ROM SHA-256 `32f199bf10da9a08c6c4e1b556b29c7606656b8a6d04e4f17d5afa74e5d98c68`; SDK04 flash SHA-256 `3c38300d559ce618ad82266c1ad5617b7b2838d9ab6e423aaa679b6c86ae02ad`. |
| Outstanding limitations | Full Hello World/FreeRTOS/countdown/restart and yoRadio have not passed. ROM diagnostics still require the explicit default-off `rom-zero-clear` experiment. Existing-model integration regressions are due. |

The earlier SDK04 product exists, but its nested bootloader build exceeded
the declared aggregate four-job bound. Preserve that resource nonconformance
and all first negatives; a product pass does not qualify the whole batch.

## Collected SPI correction and mode requirement

The human additionally requires correct flash reads in ordinary SPI, DIO and
QIO modes. Acceptance must cover mode-dependent command/address/dummy phases,
QE behavior, different addresses and lengths, and boundary crossings; reaching
one SDK marker does not qualify these modes.

Correction collected after Trace12: the supplied ROM `Enable_QMode` sets
CTRL.bit22 (literal `0x00400000` at ROM `0x40000414`), then calls
`SPI_write_status` with `0x0200`. The frontend previously transmitted one
status byte and lost Winbond SR2.QE. Dedicated WRSR now selects one or two
bytes from RD_STATUS according to that control field. The shared NOR device,
ROM and image remain unchanged. The twentieth C test prepares the real ROM
status sequence, one-byte SR2 preservation and two-byte QE clearing, plus
252 exact-data transfers: seven control profiles, six offsets and six lengths
across SPI/fast/DOUT/DIO/QOUT/QIO and disabled-FASTRD selection. All 64 buffer
bytes are checked after every transfer, including untouched tail bytes.
All twenty C tests, the 252-transfer matrix and all thirteen controller cases
passed. Trace13 with the same ROM/SDK/flash accepts the app header and loads
five segments. No firmware/image, ROM or shared NOR source was changed. This
qualifies the tested functional read modes for the selected Winbond profile;
physical DQ waveforms, timing, other manufacturers and unsupported transfers
remain outside that evidence. Preserve the requirement for future changes.

## Collected application startup DPORT and next RTC interrupts

1. Completed: recover the original exception context around the unmapped read at
   `0x3ff00000` (`NMI_INT_ENABLE_REG`). Follow the SDK/ROM's actual use and
   derive the gate/mask/reset contract before implementing it. The stopped
   Trace13 PC/EPC reflects a later exception and must not be used as the
   original failing instruction.
2. Keep the subsequent panic-handler write to `0x3ff20c18`
   (`INT_ENA_WDEV`) distinct. Exact ELF/source review maps that secondary EPC
   to `panicHandler`, `panic.c:160`. Do not create broad Wi-Fi/IRQ MMIO storage
   merely to silence a cascading panic.
3. Collected: implement the justified ESP8266 DPORT/interrupt behavior in the existing
   QEMU structure, with real effects on the affected source/gate and negative
   tests for unknown fields. Preserve per-instance CPU/clock/IRQ state and
   rerun the qualified SPI/RTC/cache/boot suites plus stock SDK startup.

## Then: qualify FreeRTOS and restart

1. Preserve Trace13's verified image acceptance, five-segment load and entry
   into application startup as the baseline. Correct subsequent missing
   peripheral behavior from official SDK/TRM/ROM evidence; do not replace SDK
   services or introduce an alternative interpreter.
2. Implement required per-instance clock, FRC timer, interrupt, watchdog and
   reset contracts as actual traces reach them. Reuse QEMU clock/timer/IRQ
   infrastructure, retaining ESP8266 register semantics. Test actual exception
   vector/handler delivery as well as pending bits, acknowledgement and
   deassertion. Use virtual time for clock/divider/wrap and delay tests.
3. Resolve or explicitly qualify the SAR zero-write accommodation from
   behavioral evidence. It is not evidence of ADC/radio/calibration support;
   do not replace it with an always-ready value or another chip's register.
4. Accept ordinary SDK Hello World only when the unmodified example prints
   `Hello world!`, chip/flash information, every countdown value from 10 to 0,
   `Restarting now.`, and another greeting after `esp_restart()`. Verify the
   countdown is driven by `vTaskDelay`/FreeRTOS scheduling and the restart is
   requested by the guest. A synthetic marker, ROM banner, host QMP reset or
   direct `ets_printf` component cannot satisfy this gate.

## Then: our ESP8266 yoRadio

1. Obtain an exact firmware handoff from its owner. The local
   `C:/Work/yoRadio/.worktree/esp8266-native-port` branch is a native RTOS SDK
   v3.4 port, not an assumed Arduino build. On this review its HEAD was
   `73ed2d23d5586338a41038b212ef01a37f60ca60` with active unrelated edits.
   Do not freeze, overwrite or build those changing inputs implicitly.
2. Bind the handed-off source, SDK/submodules, board profile, partitions,
   linker map and all firmware artifacts. Follow that repository's firmware
   retention rules through its owner. Use a separate bounded build capsule;
   reuse existing tools without installing or updating dependencies.
3. Boot that exact image on this ESP8266 model. Collect initialization, reset,
   memory use and every missing peripheral boundary. Qualify the selected
   GPIO controls, optional OLED/software I2C, SPI-PDM or I2S/SLC DMA and storage
   paths according to the actual profile. Reuse existing external devices
   where their bus contracts match.
4. Implement and state the guest-facing network/controller boundary before
   claiming networking. Host networking alone, another chip's Wi-Fi device
   or host SDK-function interception cannot establish ESP8266 binary-driver
   compatibility. Keep synthetic network fixtures distinct from RF behavior.
5. Qualify UI/control status, play/stop, station selection and decoding/output
   using a bounded local HTTP fixture with a nonmusical test signal or
   separately authorized local media. Bind expected data and decoded output;
   preserve private Wi-Fi/settings files and consumer runtimes. A boot banner
   alone does not complete yoRadio acceptance.

## Compatibility and integration gates

Before integration, inspect the exact diff against the agreed current main
and coordinate any merge/build with its owner. Run meaningful established
ESP32/ESP32-C3/ESP32-S3 regressions on the exact proposed source/products,
including affected UART/clock/reset/SPI/cache/IRQ/network contracts and
machine registration/defaults. Unchanged source/object hashes are useful
scope evidence, not a substitute for required behavioral regressions.

Keep every other model's state, MMIO, clocks, reset, IRQs and initialization
unchanged. Any shared-code correction needs its own reviewed contract and
regression evidence. Publication of this topic branch does not mean it is
integrated, fully qualified or promoted to installed runtimes.

## Execution and evidence rules

Use a fresh output directory for every changed source/argv. Freeze exact
source, command arrays, tool/input hashes, owner, time/process bounds and
expected outcomes. Preserve the first negative and collect complete afterpins
and natural final Job zero before another case. Do not restart an uncollected
actor. Keep process-local no-bytecode settings and readonly shared inputs.

The reviewed small compiler family permits sequential direct commands with
one compiler and a 300-second bound, after a concrete resource notification.
Sustained/full SDK builds need a new aggregate resource assessment covering
all nested builds; an outer `-j` flag alone is insufficient. Functional guests
use separately frozen notifications, one VM at a time and independent outputs
and sockets. Host benchmarks, physical access and consumer replacement remain
outside these cases.

Commit each completed source or evidence/plan change separately. Before any
push, inspect the exact outgoing files, complete newly exposed history and
selected ref for personal data/secrets, and preserve ROM/table provenance and
license notices. The human requested this topic branch, not unrelated refs,
firmware/settings, build outputs, installations or publication of main.
