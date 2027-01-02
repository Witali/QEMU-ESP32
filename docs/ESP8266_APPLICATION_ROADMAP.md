# ESP8266 SDK to yoRadio execution roadmap

Updated 2 January 2027. This is the detailed execution plan for the active
goal; it does not replace or narrow that goal.

**Current status: active; complete hardware/register emulation is the primary path.**
The original firmware image must run without patching, a QEMU-specific rebuild
or an added OpenETH guest driver. The human keeps the
[HLE design](ESP8266_WIFI_HLE.md) as a separate experimental mode and directs
continued hardware/port implementation. Its inspector and vendor-free fixture
constructor have eight and six ordinary/optimized pure controls respectively;
no runtime hook or experimental guest is qualified, and shared-CPU candidates
remain unapplied. The immediate hardware gate is now the internal-I2C
host1/block `0x62`/register7 read command from the actual SDK/ROM caller,
with a bounded physical reference where feasible.
The [status-reference investigation](ESP8266_RFPLL_STATUS_REFERENCE.md) now
joins the SDK's bit7 polling policy and identifies the saved board trace's
first-eight coverage gap. The passive full-counter/bounded-change observer
passes native O0/O2 controls and the seven-stage SDK build, independently
collected. Strict decoder and mocked restore controls pass ordinary/optimized
Python. Actual final-ELF/reachable-code checks are independently reviewed.
The single physical reference and subsequent collection complete naturally;
the original full Flash is restored/readback-verified and serial/processes
are closed. The extended frame observes returned-value and SDK-bit7 predicate
changes, with a truncated detailed-change prefix and continuing full counters.
The next gate is to join these changes to their SDK/ROM initiating operations;
reset defaults, analog latency and calibration-ready meaning remain unknown.
No calibration-ready result has been added to the device model, and no QEMU
run of the new instrumented image is credited by this physical reference.
The [control/status order observer](ESP8266_RFPLL_ORDER_REFERENCE.md) now
includes the previously omitted writes and preserves the first status read
after every selected write. Its ten native cases pass at O0/O2; sixteen
decoder and twenty-three mocked lifecycle controls pass ordinary/optimized
Python. The new seven-stage SDK build and owner final ELF/CFG/image checks
pass, including the actual SDK register0 bits6/5 sequence. The fresh physical
case and full original-image restoration now complete. Independent final-image,
protocol and software/typed-closure checks pass. A retained SDK-compatible
write shape is followed by status reads and a polling-predicate transition;
this is journal-order association, not physical causality or measured latency.
The next source gate is a separately opt-in poll-state model with explicit
synthetic lower bits/delay, preserving default rejection and all old workflows.
Real guest event loops/lwIP, packet exchange and the actual yoRadio goal remain
required. Original firmware stays unchanged under either model.

The [collected RFPLL-named sequence subset](ESP8266_RFPLL_RESET_SEQUENCE.md)
admits only the fixed SDK/ROM host0/block `0x63`/register1 write under an
independent opt-in. Both complete instruction bodies and callback/literal
authorities join. The previous 90 C bodies are preserved; all 93 C cases and
27 controllers pass, including actual mask-ROM component execution. Unchanged
Hello World retains eleven +/-2% delays, two ROM entries/two greetings and
maximum virtual error 0.039983%. The option-off station retains its old first
panic; option-on reaches actual write32 `0x60000d04`/PC `0x4010472d`, issuing
the read command for host1/block `0x62`/register7. Both generic invalid-access
keys are absent. Bus timing/storage remain approximations; physical PLL reset,
station initialization and networking are unqualified. The source and compiler
have independent positive collections; all four runtime families also have
an independent retrospective review/collection, without replay or backdated
launch approval. No installed runtime was replaced.

The preceding hardware-model channel-control milestone remains collected:
The [default-off 0x600005c8 profile](ESP8266_RF_CHANNEL_CONTROL.md) supports
the exact SDK bits20..23 set/clear/readback sequence with a separately
declared synthetic initial word. A bounded ROM-loader reference observes
masked set/clear readback and restores the original field; physical meaning,
cold-reset values and RF/clock effects remain unqualified. All 90 C methods
and 26 controllers pass. Stock Hello World retains the complete eleven-delay
+/-2%/two-ROM/two-greeting restart cycle, maximum virtual error 0.039983%.
With the profile enabled, station initialization advances to actual write32
`0x60000d00`, host0/block `0x63`/register 1, PC `0x4010481a`; the generic
invalid-access key is absent. No connection or completed station init is
claimed. Its next hardware boundary and missing passive trace coverage remain
recorded as the preserved preceding checkpoint. Full
network/yoRadio work remains open, and installed runtimes are unchanged.

The preceding explicit RF-channel subset remains collected on its own
source/products:
The [new default-off channel/SDM profile](ESP8266_RF_CHANNEL.md) passes all
87 C methods and 26 compatibility controllers, preserving the preceding
84 methods. A component executes the unchanged mask-ROM SDM function over
two passes, separately from SDK restart. Unchanged Hello World retains all
eleven +/-2% delays, two ordered ROM entries/two greetings and maximum virtual
error 0.039983%. Channel off preserves the previous register 1 boundary;
channel on completes that write and reaches actual read32 `0x600005c8`,
PC `0x4025752e`. SDK initialization and network acceptance remain false.
Next, establish this new read/RMW contract from ESP8266 documents and exact
SDK/ROM callers, using a bounded restored-board reference where feasible.
Readback, zero reset and transfer latency remain explicit model assumptions.

The preceding running-SDK I2C board reference and RX checkpoint remain
collected on their original source/products:
The [RX subset](ESP8266_DIG_RX_CONTROL.md) qualifies the separately enabled
`0x60009a2c` bit19 read/clear/restore and `0x60009b60` bit0 software toggle.
All 84 C cases and the full 25-row graph pass, including actual relocated,
byte-identical SDK leaf execution. Hello World retains eleven +/-2% delays,
two ROM entries/two greetings and maximum virtual error 0.039983%.

The original default station owner-negative remains preserved: its guest
diagnostic is clean, but a later stopped counter is not an atomic first-panic
sample. A separate source-bound event/order assessment composes that actual
default evidence without replay. The enabled station completes the initial
RX write, then reaches a different internal-I2C command: write32 `0x60000d04`,
host1/block `0x62`/register 1, PC `0x4010481a`, joined from first-panic operands.
Its generic invalid-access key is absent. No receiver/RF/network acceptance
is inferred. See the [collected result](validation/esp8266-dig-rx-control.json).

That later host1 tuple and its callers were established using the
[running-SDK internal-I2C reference plan](ESP8266_I2C_REFERENCE.md). Source
inspection distinguishes the SDK's PHY callback table from the mask-ROM global.
The optional observer forwards the actual SDK operations and records bounded
arguments/results in RAM. Its board reference and full original-image
restoration are collected: genuine init/start/stop/deinit success, twenty
application checkpoints and 91 callback records, with explicit prefix limits.
Register 1 and SDM readback/reset/latency semantics remain unproven; the
same-image QEMU diagnostic is collected and derives the rejected host1/block
`0x62`/register 1 write at `0x60000d04`, PC `0x40104a72`, from actual first-panic
operands and ELF bytes. Its generic invalid-access field is absent. On the
board the SDK call returns and full init/start/stop/deinit succeeds; QEMU
station initialization remains unaccepted.
The subsequent channel-model qualification is recorded above; it does not
upgrade the board reference into measured readback/reset/latency behavior.
The preceding host1
milestone remains collected on its original source/products:
The [independent host1 subset](ESP8266_RF_I2C_HOST1.md) appends separate state
for block `0x62`, registers 0/4/10/11, while preserving ROM hosts 0/2/4. Byte
storage, zero reset and 1000 ns completion are explicit software approximations;
no PLL-lock, calibration, RF-ready, clock or IRQ effect is synthesized.
Actual products pass all 81 unskipped C cases, the composed eighteen preceding
controllers, real-ROM component and five expected startup rejections.
Thirty-nine pure observer controls pass ordinary and optimized Python.
Hello World completes eleven +/-2% virtual delays, two ordered ROM entries
and two greetings; maximum absolute error is 0.039983%.

Host1 off retains panic PC `0x4010481a`, with no generic access field. Host1 on
completes the initial SDK command and reaches genuine read32 `0x60009a2c`,
PC `0x40258c8d` in `stop_dig_rx`. The original fixture and manifest-preflight
negatives remain preserved; the corrected test-only binary is a separate
producer and the model was not rebuilt for that fixture fix. The connected
board's port/family was identified separately under sole physical ownership;
that check did not modify firmware or qualify analog behavior. See the
[collected result](validation/esp8266-rf-i2c-host1.json).

At that checkpoint, the next contract was the `0x60009a2c` read/RMW from
SDK/ROM and an appropriately instrumented physical reference. Initialization,
MAC/DMA/IRQ/network traffic and our exact yoRadio handoff remain open. Installed
and consumer-pinned runtimes remain unchanged.

The preceding synthetic PBUS transfer milestone remains collected on its
original products:
The [independent default-off transfer subset](ESP8266_PBUS_TRANSFER.md) supports
canonical mode1 packets and one shared five-word window with fourteen aliased
fields. Write-to-window mirroring is explicitly our functional assumption;
modeled wire latency is zero and no RF-ready/calibration result is synthesized.
Actual products pass 78 C tests, eighteen preceding compatibility controllers,
one actual-ROM component controller and five expected startup rejections.
The ROM component executes six force and ten read entries over two passes.
Unchanged Hello World passes eleven +/-2% virtual delays, two ordered ROM
entries and two greetings; maximum absolute delay error is 0.039983%.

With earlier profiles retained, transfer off preserves packed-store panic PC
`0x402560c6`. Transfer on with five fixed zero input words reaches internal
I2C write32 `0x60000d04`, PC `0x4010481a`, ROM host 1/block `0x62`/register 0.
This is joined from the first guest panic frame and exact SDK store, with no
generic invalid-access field or EXCVADDR observation. See the
[collected result](validation/esp8266-pbus-transfer.json).

At that checkpoint, the next contract was odd-host internal I2C from SDK/ROM and the
[ordered source review](ESP8266_REPOSITORY_REVIEW_PLAN.md), preserving existing
ROM hosts 0/2/4 and their bank/busy/reset behavior. Later
initialization, MAC/DMA/IRQ/network behavior and the exact yoRadio handoff
remain open. The [source reuse matrix](ESP8266_SOURCE_REUSE_MATRIX.md) records
checked contracts and deferred repository passes. No physical-board operation
or installed-runtime replacement occurred in this continuation.

The host1 successor independently joins 35 SDK instructions/three literals and
ten mask-ROM instructions/two literals. Its original compatibility attempt
has a classic outer positive and 77 C positives before the compact-global
fixture fails. The positive 23-row successor composes only that actual outer
prefix with the corrected full C controller and never-run suffix; it does not
relabel the failed family or claim all negative inner guests had clean QMP
closure. The physical family-only check is separate from register semantics.

The preceding [MAC/PHY control](ESP8266_MAC_PHY_CONTROL.md) qualification remains
72 C tests/eighteen controllers on its original products. Thirty-three pure
observer controls passed ordinary and optimized Python for the earlier PBUS
mode interface. That mode-only proof did not imply transfer execution. The
new transfer stage passes 36 observer plus five fixture/isolated-CLI controls
in each Python mode; physical PBUS effects remain unqualified.

The previous pause was explicitly superseded by the human's physical Wi-Fi
comparison request. That [finite comparison is now collected](ESP8266_PHYSICAL_WIFI_CHECKPOINTS.md):
twenty physical and six QEMU checkpoints, full original-firmware restoration,
and all owners closed. Its strict initial-frame negative and separate offline
recovery remain explicit. The full application/model goal is still incomplete;
the later opt-in model now advances past both `0x60000598` and `0x3ff20c70`.

The [RF-init field word](ESP8266_RF_INIT_FIELD.md) is now collected: 70 C
tests, eighteen compatibility controllers and full Hello World +/-2% with
two ROM entries/two greetings. Its independent approximation implements only
the exact SDK RMW and configured-input reset at `0x60000598`. With explicit
input `0` it reaches a read at `0x3ff20c70`, PC `0x40257d24`; with the new
profile off, the earlier `0x60000598` boundary remains. The next WDEV contract
and Wi-Fi initialization/association/DHCP/packets remain open.

The [PBUS software-word checkpoint](ESP8266_PBUS_WORD.md) is collected:
68 C tests, eighteen compatibility controllers and another complete Hello
World cycle with all eleven virtual delays within +/-2%. The profile is
independent and default-off; it preserves the ROM-polled bit31 rather than
manufacturing completion. With explicit synthetic initial word `0`, the
official station now reaches a 32-bit read at `0x60000598`, PC `0x40257d0e`.
Without the new profile, `0x600005a0` remains the observed boundary. Both are
clean diagnostics, with station initialization/network acceptance still false.
The [retained ROM listings and commented comparison](ROM_COMPARISON.md)
preserve the reviewed evidence and its limits for the next step.

## Required end state

Run the unmodified official ESP8266 RTOS SDK Hello World in this QEMU ESP8266
model through real ROM/flash startup, SDK/FreeRTOS initialization, UART output,
delays and application-requested restart. Then run our actual ESP8266 yoRadio
application in the same model. Preserve existing ESP32, ESP32-C3, ESP32-S3 and
other model behavior, defaults and supported workflows throughout.

Work stays in the established QEMU tree and the existing isolated integration
branch. Installed and consumer-pinned emulators remain unchanged unless their
replacement is separately authorized.

The human explicitly resumed work after reporting the local Daybreak scan
complete; its findings were not independently read and no clean-scan result
is claimed. The [latest station continuation](ESP8266_WIFI.md) passes sixteen
compatibility controllers on a fresh full build after the main security update,
59 ESP8266 C tests and a complete Hello World +/-2% restart cycle. The observed
SAR bit-0 sequence now passes under the explicit approximation. A clean station
diagnostic originally reached the data read at `0x60009800`. Its later
[explicit synthetic input](ESP8266_PHY_SAMPLE.md) passes 61 C tests, sixteen
compatibility controllers and full Hello World. The ordinary station retains
that fault; with supplied value `0`, its next actual read is `0x60009b00` in
`ant_switch_init`. Network initialization and connection remain open, and all
earlier panics/collection/setup negatives stay retained.

The later [antenna-startup profile](ESP8266_ANT_INIT.md) now passes 63 C tests,
sixteen compatibility controllers and another full +/-2% Hello World cycle.
It is independent and disabled by default. With both explicit sample `0` and
this profile, the station reaches a 32-bit read at `0x600005e8`, PC `0x40257c8b`
in `chip_v6_rf_init +0x43`. The ordinary profiles retain both earlier boundaries;
station initialization and all network/yoRadio goals remain open.

The [qualified RF-init software word](ESP8266_RF_INIT_WORD.md) now passes 65 C
tests and eighteen composed compatibility controllers on nine fresh full-build
products, including the main RGB/GDMA corrections. Full Hello World repeats
eleven +/-2% delays and its guest-requested restart. Both explicit RF inputs
advance the station to an unsupported RTC clock-profile write at `0x60000710`,
PC `0x40257cb9`. At that checkpoint its source-derived `0xf2000000` profile
was not implemented; the generic invalid-access field is absent for that
historical custom diagnostic.

The later [RTC software-profile qualification](ESP8266_RTC_CLOCK_PROFILE.md)
passes 66 C tests, eighteen fresh compatibility controllers and full Hello
World +/-2%. The two fixed RF inputs now reach a 32-bit read of `0x600005a0`,
PC `0x40257cf2`. A separate reversible loader-state bit-25 observation closed
with original-bit restoration; it does not establish SAR or clock semantics.

## Evidence at this checkpoint

| Area | Actual result | Remaining requirement |
| --- | --- | --- |
| Initial integrated model | Code `2ed030225d` built; fourteen compatibility controllers passed, including 52 ESP8266 C tests and 252 SPI transfers | Later qualifications below bind their actual new products |
| Stock Hello World | Complete unchanged SDK cycle, eleven +/-2% delays and two greetings on `bd6b73e239` | Physical timing/calibration and broader SDK coverage remain separate |
| Saved delay observation | Eleven brackets were 1,038,521..1,097,151 us; their mean midpoint was about +6.7% | Diagnose and reduce the error rather than rescale a counter to fit this run |
| Earlier policies | The immutable +/-3% witness failed; the separately published +/-10% reassessment passed the saved brackets | Preserve both historical results |
| Controlled timing comparison | Same model/SDK/ROM: sleep-on +6.814623%; sleep-off +0.017009%, all eleven delays within +/-2% | Host-paced negative and non-atomic snapshot limits retained |
| Fresh corrected SDK test | [Complete restart qualification](validation/esp8266-sdk-restart-20261229.json): maximum virtual-delay error 0.039983%, no ROM/SDK patch or host reset | Historical timing-only negative remains immutable |
| Reset path | DPORT/WDT/RTC/SAR controls plus shared Xtensa mask correction pass actual ROM re-entry and a second greeting | Undocumented analog/reset fields remain explicitly approximate |
| Official station example | RX subset passes 84 C tests, full 25-row graph, actual SDK leaf component and full Hello +/-2% | Actual initial completion precedes one accepted RX write; next write32 `0x60000d04`, host1/block62/register1, PC `0x4010481a`, generic key absent. Station initialization/association/IP/packets stay open |
| ESP8266 network frontend | Not implemented | SDK startup alone cannot establish association, DHCP or packet exchange |
| yoRadio | A local native ESP8266 project exists | No exact application handoff, emulator build or execution has been qualified |

The earlier paired delay diagnostic remains withdrawn and **NEVER RUN**. The
human has now explicitly resumed timer diagnosis, so new experiments need fresh
inputs, outputs, bounds and ownership; the old packet is not silently reused.

## Accuracy policy selected for the correction

The target for the corrected one-second application-delay test is **+/-2%**,
or **980,000..1,020,000 us**. SDK04 uses a 100 Hz FreeRTOS tick: one tick is
10 ms. This budget allows one tick of scheduling quantization and a further
10 ms for the observed application/measurement boundary. It is a chosen test
policy, not a claim about the physical oscillator specification.

Counter arithmetic, divider changes, compare deadlines, wraparound and IRQ
state must also have exact unit tests in their specified ticks/units. A broad
application tolerance cannot excuse incorrect register semantics. Report the
measurement brackets and distinguish virtual time, host time and counter units.
Do not edit an immutable old receipt or reinterpret its pass/fail criterion.

## Progress ledger

Only completed, evidenced milestones are checked. Prepared cases are not
completed execution, and passing one milestone does not complete the full goal.

- [x] Initial current-main model integration built and passed the fourteen
      ESP8266/ESP32/C3/S3 compatibility controllers recorded above.
- [x] The unchanged official station app compiled/linked into verified ELF,
      application and 2 MiB flash products using pinned read-only SDK components.
- [x] Detailed roadmap saved and referenced by the human in the active goal;
      the new corrected-delay target is +/-2%.
- [x] Fresh paired timing diagnostic collected; the observed excess is localized
      to host-paced icount idle/interrupt delivery, without frequency rescaling.
- [x] Corrected SDK launch/measurement profile passes ten observer unit tests
      and a fresh eleven-interval +/-2% SDK delay check. Chip clock/IRQ code is
      unchanged and retains its prior component qualification.
- [x] Normal SDK application restart and a second Hello World greeting proved
      with eleven +/-2% delays and no host reset or guest patch.
- [x] Shared masked-watchpoint correction passes 58 CPU cases/61 passes and
      fresh fourteen-controller ESP8266/ESP32/C3/S3 compatibility.
- [x] Official station guest startup boundary actually observed: application
      entry followed by a missing RNG-register fault, not Wi-Fi startup success.
- [x] Candidate WDEV_RAND mapping reuses the existing ESP32 RNG implementation;
      two C units/two links and four Meson source-selection controls passed.
- [x] Qualify RNG read/write survival with fifteen affected-model controllers
      and a fresh complete eleven-delay +/-2% Hello World restart cycle.
- [x] Complete a clean station diagnostic after the observed SAR bit-0 fault
      and the separate QMP event-limit collection negative; no station or
      connection success follows from the RNG/Hello results.
- [x] Qualify the SAR/observer successor with a fresh full security-updated build,
      sixteen compatibility controllers, full Hello World +/-2% and station
      evidence; preserve earlier negatives.
- [x] Qualify the declared `0x60009800` software data-field boundary through an
      explicit default-off synthetic 13-bit input. The
      [qualified sample contract](ESP8266_PHY_SAMPLE.md) retains unknown physical
      meaning/validity/capture behavior and does not claim an RF measurement.
- [x] Compile the private raw BB sample input and its new C test cases with
      unchanged retained objects, tools and inputs; collect processes naturally.
- [x] Qualify default/sample behavior, startup range rejection, reset retention,
      full Hello World and both ordinary/supplied-input station diagnostics.
      All 61 C tests and sixteen compatibility controllers passed; the original
      missing-ROM range setup negative remains retained alongside the corrected
      two-case proof, without replaying the passing controllers.
- [x] Qualify the declared software sequence beginning at `0x60009b00` in
      `ant_switch_init` through an independent default-off readback profile.
      The [antenna-startup contract](ESP8266_ANT_INIT.md) passes 63 C tests,
      sixteen compatibility controllers, full Hello +/-2% and three station
      diagnostics. Physical antenna/RF/CCA semantics remain unknown.
- [x] Qualify the explicit software-facing `0x600005e8` read/RMW boundary in
      `chip_v6_rf_init`. The independent default-off
      [software-word profile](ESP8266_RF_INIT_WORD.md) passes 65 C tests,
      eighteen composed compatibility controllers, full Hello +/-2% and five
      clean station diagnostics. Thirty-nine pure observer methods pass ordinary
      and optimized Python. The long-socket setup negative remains retained;
      a successful short-path successor executes only its failed row and the
      fourteen never-run rows, without replaying the completed three-row prefix.
- [x] Collect two bounded read-only loader snapshots of `0x600005e8`; agree on
      selected field observations and close the serial owner naturally. Keep
      raw values local and distinguish loader state from SDK/power-on behavior.
- [x] Qualify explicit initial-word input and source-bound RMW field preservation
      with four fixed synthetic seeds, without hardcoding physical values or
      inferring RF/clock/readiness semantics from the snapshots.
- [x] Qualify the SDK-observed additional RTC `0x60000710` profile. The
      source-derived operation ORs bit 25 into the admitted `0xf0000000`
      model profile. The new 66th C case, eighteen compatibility controllers,
      full Hello +/-2% and two fixed RF-input station diagnostics pass; unknown
      physical meaning and existing clock/IRQ/reset behavior stay explicit.
- [x] Cross-reference the word in three retained ROM routines and complete one
      reversible bit-25 loader-state reference with original-bit restoration
      and serial closure. No SAR-conversion, frequency or radio claim follows.
- [x] Qualify the SDK-observed `0x600005a0` read/RMW as an explicit software-word
      approximation, preserving the ROM-polled bit31. The collected 68 C tests,
      eighteen controllers and full Hello cycle do not establish hardware
      completion, calibration or readiness effects.
- [x] Qualify the independent `0x60000598` SDK RMW/readback profile with 70 C
      tests, eighteen controllers, full Hello +/-2% and both station boundaries.
- [x] Review the initial MAC/PHY source contract, corroborate the actual ROM
      bit1 read and SDK clear, and qualify the independent `0x3ff20c70` profile.
      Actual products pass 72 C tests, eighteen controllers, full Hello +/-2%
      and both station diagnostics. Thirty observer controls pass ordinary
      and optimized Python. Broader repository/RF passes remain deferred.
- [x] Qualify the independent PBUS bit0 and companion bit27 software-mode
      subset with 75 C cases, eighteen controllers, full Hello +/-2%, both
      station diagnostics and 33 ordinary/33 optimized observer controls.
      Preserve the absent generic-access field and distinguish the later
      packed-command store from the original unsupported read.
- [x] Qualify a separate default-off synthetic PBUS transfer subset: canonical
      packets, five shared words/fourteen fields/32 read aliases, 78 C cases,
      eighteen preceding controllers, real-ROM component, five startup guards,
      full Hello +/-2% and default/explicit station diagnostics. Mirroring and
      zero modeled latency are declared assumptions, not physical RF results.
- [x] Establish the next odd-host internal-I2C write at `0x60000d04` and its
      state/packing/reset contract without aliasing existing ROM hosts 0/2/4.
- [x] Implement and compile the separately gated host1 control-byte candidate,
      verify its SDK/ROM instruction/literal joins and pass 39 ordinary/39
      optimized observer controls. Preserve the fixture/preflight negatives.
- [x] Qualify the corrected 81-case compatibility composition, full Hello +/-2%
      and default/enabled station diagnostics on the actual host1 products.
- [x] Establish the next actual `stop_dig_rx` read/RMW at `0x60009a2c`, preserving
      strict behavior and keeping unknown receiver/analog effects explicit.
- [x] Qualify the independent two-word RX approximation, 84 C cases, complete
      compatibility graph, actual SDK save/restore component and full Hello
      +/-2%. Preserve the default counter-phase negative and compose only its
      real clean diagnostic/event evidence; do not replay or relabel it.
- [ ] Establish the later actual host1/block62/register1 command at
      `0x60000d04` and its callers before expanding the analog byte bank.
- [ ] Establish broader physical PBUS/analog effects and required RF/status
      behavior; the synthetic register-file subset does not qualify them.
- [x] Build and qualify the explicitly instrumented official station example,
      collect physical UART checkpoints with preimage restoration, and compare
      the same programmed image in QEMU under the saved physical-checkpoint
      plan. Twenty physical records include an intact initial frame recovered
      offline; the strict original collector remains negative. QEMU produces
      six records before its actual driver read at `0x600005a0`; physical
      initialization/start succeed. Entire original Flash restored/read back.
- [ ] Required peripheral examples and real modeled network traffic qualified.
- [x] Read-only review of the actual native yoRadio candidate distinguishes
      defaults from an actual application handoff. The 1 January recheck finds
      committed CPU160/QIO40/4 MiB/I2S-PDM defaults and a 3072-byte main-task
      stack; earlier DIO/SPI-PDM observations are historical. No immutable
      application handoff or execution is inferred.
- [ ] Our exact yoRadio handoff boots and operates with its selected network,
      decoder, DMA/audio and control configuration.
- [ ] Final affected-model regressions and integration evidence complete.

## 1. Diagnose and correct the timer discrepancy

Current evidence selects explicit `sleep=off` for deterministic SDK virtual-
time validation and accepted UART LF timestamps for +/-2% assessment. The
[collected comparison and limits](ESP8266_DELAY_DIAGNOSIS.md) preserve the
host-sleep negative, unchanged clocks and the earlier incomplete reset. The new helper's
fresh [SDK-cycle timing gate](validation/esp8266-sdk-hello-2pct-20261229.json)
has passed; the later [restart correction](ESP8266_RESTART.md) also completes
the full SDK cycle. No chip-clock compensation was introduced. Physical clock
calibration and host-paced execution remain separate future work.

1. Bind the actual SDK ELF/config, ROM and emulator product. Confirm CPU clock,
   `g_esp_ticks_per_us`, `_xt_tick_divisor`, tick frequency and timer source.
2. Trace the source relationship between CPU CCOUNT/CCOMPARE, the FreeRTOS tick
   handler, QEMU virtual time and WDEV_COUNT_REG. A cached interrupt-log CCOUNT
   value is not an independent frequency measurement.
3. Prepare finite isolated observations at application-delay boundaries and
   timer interrupt entry/rearm. Record elapsed CCOUNT, compare value, RTOS tick
   progress and WDEV/virtual timestamps without patching the SDK's algorithm.
4. Separate counter-frequency error, missed/late compare delivery, fractional
   tick loss, idle/sleep scheduling and observer overhead. Compare deterministic
   virtual execution with host-sleep behavior only in newly frozen cases.
5. Change the smallest proven faulty contract. Keep an ESP8266 policy private
   to this model. A shared Xtensa/TCG fix requires explicit contract review and
   meaningful regressions for existing affected chips before integration.
6. Test 80/160 MHz selection, a compare already pending, IRQ mask/unmask,
   wraparound, idle/wakeup and reset as applicable to the actual fault.
7. Run fresh unmodified SDK delays against the +/-2% target, including repeated
   intervals and a reset cycle. Retain the original +6.7% observation and all
   first negatives. A timing pass does not by itself accept SDK restart.

Exit: a source-bound explanation, a qualified correction, exact affected unit
tests and actual SDK delay brackets meeting the selected policy. If the cause
is not proved, save the observations and keep this stage open.

## 2. Complete the Hello World reset cycle

Completed on source `bd6b73e239`; the retained steps below describe its evidence
contract. Approximate silicon behavior and later yoRadio remain unqualified.

1. Inspect the actual `clockgate_watchdog` accesses and their callers. The
   observed DPORT bit 3 use does not describe every field or reset effect.
   Follow the complete DPORT/WDT/RTC/software-reset chain rather than treating
   the first missing address as a reset command by assumption.
2. Derive reset values, read/write behavior, clock gating, pending IRQ and
   counter retention from official ESP8266 material and the bound SDK/ROM.
   Clearly label any explicitly authorized approximation and its limitations.
   Where those sources are insufficient, use separately bounded physical
   UART/RAM probes. The [physical reference plan](ESP8266_PHYSICAL_REFERENCE.md)
   also retains Pico-based external JTAG as a possible later, unqualified route.
3. Add chip-private state/wiring and meaningful reset/gate/IRQ tests. A silent
   NOP, forced-ready result, skipped SDK call or injected host reset cannot
   establish the application's normal restart.
4. Execute the complete official flash image from reset with all experimental
   machine options recorded. Do not substitute direct ELF entry for ROM boot.

Exit: real SDK/FreeRTOS startup, first greeting, full countdown, accepted delay
brackets, application-requested restart and a second greeting. Critical-path
MMIO must have an explained contract, and the finite guest must collect cleanly.

## 3. Use official peripheral examples as executable specifications

Use the official ESP8266 RTOS SDK revision
`89a3f254b63819035f65d9c5dcdae8864f1a6a8a`, its headers/drivers and the ESP8266
TRM as the first authorities. Compare other implementations only after source,
license and behavior review. Similar ESP32 peripheral names are not evidence of
identical ESP8266 registers or clocks.

Official ESP8266 descriptions take priority over ESP32-family implementations.
Use the [source-bound reuse review](ESP8266_REUSE_REVIEW.md) to separate proven
common infrastructure from chip-specific contracts. Where documentation is
incomplete, keep exact SDK/ROM usage and condition-bound physical observations
separate, and label any remaining approximation explicitly.

| Official example under `examples/peripherals` | Required observations |
| --- | --- |
| `uart_echo`, `uart_events`, `uart_select` | FIFO state, RX/TX ordering, configured baud, interrupt acknowledgment and reset |
| `gpio` | Direction, input/output levels, edge/level interrupts and reset |
| `hw_timer` | Actual FRC divider, reload/one-shot/periodic deadlines, wrap and IRQ behavior; distinguish it from the CPU RTOS tick |
| `spi/normal_performance`, `spi/high_performance` | Transfers, command/address/data phases, FIFO lengths, completion/IRQ and reset |
| `i2c` | Determine whether the example uses software GPIO I2C; test open-drain/ACK behavior separately from internal analog I2C |
| `i2s` | ESP8266 I2S/SLC register contract, descriptors, ownership, continuous DMA, sample clocks, IRQ and reset |
| `adc`, `pwm`, `ledc`, `spi_oled` | Add when the selected application configuration actually depends on them |

External SPI flash qualification remains separate from the general SPI-host
example: retain SPI/DIO/QIO read tests, address/page/sector boundaries, status/QE
handling and reset/cache mapping. Use standard QEMU SSI/NOR/char/block/device
infrastructure where its contract matches; keep chip-specific frontends private.

For each selected example, save exact source/config/product, expected behavior,
actual result and first unsupported access. Preserve a failing official example
as evidence; do not alter it just to obtain a passing log.

## 4. Finish the current official Wi-Fi station diagnostic

1. Preserve the collected corrected small firmware build and its unchanged
   station app with synthetic lab credentials. Reuse of pinned SDK components
   is separate from a full SDK rebuild. Preserve the first dependency-flag
   failure and the metadata-macro warning; verify the selected descriptor bytes.
2. Require a real new ELF, application image and composed flash image, with
   correct metadata/layout and unchanged shared SDK/tool inputs.
3. The [actual bounded guest](validation/esp8266-sdk-station-20261229.json)
   collected ten seconds with no host networking: it reached application entry
   and panicked reading `0x3ff20e44`, PC `0x4024397a`, `esp_random` +6. Initialization
   completion, connection/retry events and IP acquisition were not reached.
   The SDK's `hw_random.c` reads `WDEV_RAND`; this is a concrete missing-device
   dependency. Preserve it while continuing timer correction; do not replace
   the SDK call with a success/zero stub.
4. The [new RNG qualification](validation/esp8266-wifi-rng-write-20261230.json)
   passes shared write survival, affected-model tests and full Hello World.
   The station now reaches `phy_get_bb_evm +16`, storing bit 0 at `0x60000d48`.
   Establish that control and its following data-read contract; the function
   name alone does not define a physical EVM value. Preserve the separate
   sixteen-event QMP collection failure and qualify a bounded observer successor.
   The later [SAR qualification](validation/esp8266-sar-station-20261230.json)
   completed that successor and collected the next actual read at `0x60009800`.
   Continue with the [source-bound sample contract](ESP8266_PHY_SAMPLE.md),
   keeping its unknown physical meaning and unqualified candidate distinct
   from the completed SAR/Hello World evidence.
5. Classify startup/driver progress separately from association, IP acquisition
   and packet exchange. Do not invent a successful network result.

Exit: an actual official-example startup result and a register/device dependency
list for the next implementation stage. This diagnostic can expose blockers
before full networking exists; it does not complete the network requirement.

## 5. Implement the networking required by the actual firmware

Continue the hardware-level path below as the primary implementation. Keep the
original application image, guest driver and network stack. The
[unchanged-firmware HLE plan](ESP8266_WIFI_HLE.md) remains a separate experimental
option, disabled by default if later implemented; its current preparation is
not a replacement for register/device or physical comparison qualification.
OpenETH retains its existing separate guest-driver workflow.

The [official ESP8266 TRM](https://documentation.espressif.com/esp8266-technical_reference_en.pdf)
sections 3.3.2 and 10.2.2 describe three-word buffer descriptors in their
SDIO/SLC contexts. Their ownership/frame/buffer fields are useful primary
evidence, but do not by themselves establish the Wi-Fi WDEV register addresses,
queue selection, IRQ or RX status contract. Bind the actual Wi-Fi driver's
consumed descriptor path before reusing those layouts or an ESP32 MAC model.

1. From the observed official station path, define the required ESP8266 MAC,
   PHY-control, WDEV IRQ, buffer/descriptor and data-path contracts. Distinguish
   known fields from unresolved radio behavior and explicit approximations.
2. Implement the required model-private behavior in normal QEMU hardware
   categories, with matching `include/hw`, Kconfig/Meson wiring and tests.
   Reuse QEMU network backends and existing infrastructure where appropriate;
   do not duplicate the LX106 interpreter or add a parallel emulator framework.
3. Provide a controlled virtual network/test endpoint. Keep host networking,
   vendor-controller compatibility and physical RF interoperability as separate
   claims. Do not force SDK callbacks, return fabricated IP addresses, bypass
   authentication or replace vendor calls with success stubs.
4. Test actual station start, connection events, DHCP, addressing, bidirectional
   packets, timeouts and disconnect/reconnect against the controlled endpoint.
   Use established security implementations and synthetic test credentials.

Exit: the unchanged official station example demonstrates real modeled network
traffic at the declared abstraction boundary. If the vendor binary controller
needs unresolved hardware behavior, record that exact blocker and keep the
stage incomplete.

## 6. Freeze and bring up our actual ESP8266 yoRadio

The 1 January read-only source inventory confirms that the native
`network_service.c` uses `esp_wifi_init/start/connect/set_config` and
`tcpip_adapter_init`. Its `native_audio_output.c` uses the SDK I2S and SPI
interfaces. Multiple CMake audio selectors exist; their presence does not
select the compiled backend. No configuration strings or credentials were
copied, no source was changed in the application repository, and no immutable
application handoff, build or execution follows from that inventory.

1. Obtain an immutable source/config/toolchain/application handoff. The local
   `esp8266/rtos-sdk-native` project is the current candidate, not a qualified
   QEMU product. The 1 January 2027 read-only recheck confirms committed
   CPU160/QIO40/4 MiB defaults, I2S-PDM enabled and a 3072-byte main-task stack.
   The inspected defaults and main CMake file have no working-tree differences
   at that snapshot. Generated configuration, CMake cache and existing firmware
   artifacts may still select different settings: freeze the actual CMake
   selection, sdkconfig, audio source and partition layout with the handed-off
   image. Older DIO/SPI-PDM observations remain historical and do not select a
   current application profile. Firmware variant names or modification times
   are insufficient handoff authority.
   The board source already selects W25Q32 for a 4 MiB image. Qualify the
   selected application's actual QIO/cache/SPI and partition/OTA/NVS behavior;
   the preceding 2 MiB station evidence applies only to its own image.
2. Enumerate its actual dependencies: flash/cache/NVS, FreeRTOS timers, network,
   UART/control, I2S/SLC/PDM and any selected display, input or storage devices.
   Do not substitute an easier Arduino demo or a different audio backend.
3. Build with existing pinned tools and independent outputs. A sustained/full
   SDK batch needs an aggregate limit covering every nested build, not only
   the outer Ninja command. No install, dependency update or runtime promotion
   is implicit.
4. Boot the actual application, inspect initialization and heap/task health,
   then exercise the selected controls and storage configuration.
5. Use a local deterministic non-musical test stream or authorized user-provided
   audio. Verify network buffering, decoder output, I2S/PDM/DMA continuity and
   the emitted sample/bitstream behavior, not merely a startup banner.
   Qualify the playback clock/host-audio pacing profile explicitly: the SDK's
   deterministic virtual-delay result does not establish wall-clock playback.
6. Test stop/start, reconnect, reset and repeated playback. Qualify only the
   configured devices/features actually exercised; record remaining limits.

Exit: our actual selected yoRadio firmware boots and operates in QEMU with its
real configured network/audio path and declared controls. A mocked UI, decoded
file alone or substituted sample application is insufficient.

## 7. Regressions, evidence and integration

- Keep each change focused. Review shared contracts before touching common
  code; qualify affected existing ESP32/C3/S3 and other supported workflows.
- Reuse unchanged evidence only when its source/product/contract still matches.
  Run fresh checks for changed behavior and integration products; do not repeat
  unrelated expensive tests solely to produce another status message.
- Freeze source, tools, argv, inputs, owner, resource/time/output bounds and
  fresh namespace for each finite compiler/guest case. Observe actual resource
  reservations and collect descendants, first negatives and unchanged inputs.
- Separate executed pass, executed fail, prepared/never run and unresolved
  dependency in every report. No greeting-only or component-only completion.
- Commit completed changes after staged privacy review. Coordinate main/catalog
  ownership and authorized integration/publication; audit exact outgoing
  content and newly exposed history/refs. Never publish private physical data,
  Flash backups, real credentials or execution/backup fingerprints.

## Final completion audit

- [x] Unmodified official Hello World completes ROM/flash/SDK/FreeRTOS startup.
- [x] UART and one-second delays pass the new +/-2% criterion in deterministic
      virtual time; the unchanged clock/compare/IRQ implementation retains its
      prior unit qualification. Host wall-clock/silicon timing is not claimed.
- [x] SDK requests its own restart and produces a second greeting.
- [ ] Necessary peripherals and networking are qualified with official examples.
- [ ] Our exact ESP8266 yoRadio handoff runs with its configured network/audio
      behavior, with actual evidence beyond startup.
- [ ] Existing-chip compatibility, focused commits and integration evidence are
      complete; installed/consumer runtimes and private data remain protected.

The goal remains active until all end-state requirements are proved. Calibration
may become more precise later, but a missing yoRadio/network path cannot be
relabeled as completed technical debt.
