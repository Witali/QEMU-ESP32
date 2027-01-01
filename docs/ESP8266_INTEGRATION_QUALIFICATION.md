# ESP8266 current-main integration qualification

## Current SDK restart qualification

The [29 December collected result](validation/esp8266-sdk-restart-20261229.json)
qualifies the unchanged official SDK cycle in the explicit approximation and
deterministic virtual-time profile: two greetings, two actual ROM entries and
all eleven delays within +/-2%, with maximum absolute error 0.039983%.
The same tested product passes 58 focused CPU cases and fourteen compatibility
controllers. See [the restart contract](ESP8266_RESTART.md) for the exact scope,
preserved negatives and remaining hardware, Wi-Fi and yoRadio limits.

## Historical 28 December delay policy

The human authorizes **+/-10%** for the ESP8266 stock-SDK one-second delay
observation only: 900,000..1,100,000 us. A separate
[saved-data reassessment](validation/esp8266-delay-policy-20261228.json)
accepts all eleven retained brackets under that policy. No new guest ran,
and the original +/-30 ms negative witness remains unchanged. The normal
application reset remains unconfirmed, so complete SDK Hello World is still
unaccepted. Clocks, counter frequencies, other-chip tolerances and exact MMIO
timer tests are unchanged.

**Known technical debt — future calibration:** separate WDEV counter rate,
timer expiry, IRQ delivery/handling, FreeRTOS wake-up and UART observation.
The approximately +6.7% mean-midpoint delay estimate does not identify which
stage is responsible or measure CPU throughput.

## Retained strict observation

Candidate code `2ed030225d880f0ab5f786474ce50ce027170920` is based on main `01e54b88f8f4c03fdb582cc9e496a9d50be49112`. The fresh offline build
produced both system emulators and all four selected test executables. All
input and materialized-header namespace guards remained unchanged; process
collection ended naturally with no remaining actors.

The fourteen-controller functional graph passed: ESP8266 has 52 C positives,
the 252-transfer SPI matrix, 17 controller cases and an executed NMI/RFI3 test.
Existing Xtensa/RISC-V ESP suites have 14/22 positives, ESP32 interrupt/timing
tests 1/16, and the ESP32 MMIO matrix 274 checks. UART default/off/on, clock,
stall, CCOMPARE, CPENABLE and I2S reset controls passed. ESP32-C3 has 17 flash
cases/476 checks and two mstatus reset phases; ESP32-S3 completed 64 guest-MMIO
remaps on two vCPU threads. No test was skipped in the C test runners.

**Known technical debt — future correction:** the stock SDK delay mismatch
remains outside the original tolerance and is explicitly deferred by the human.
The separate normal-application-reset limitation remains open.

Stock SDK cycle status: **NEGATIVE**. A first greeting and the physical
board's separate success do not establish the emulator's complete delay/reset
acceptance. This capture used the original one-second ±30 ms criterion;
its strict negative and separate normal-restart requirement are retained.
See [the collected report](validation/esp8266-current-main-integration-20261228.json)
for the actual outcome. This source candidate remains experimental; installed
and consumer-pinned runtimes have not been replaced.

At that checkpoint, next work was to diagnose guest-time delay behavior using the default-off UART
line timestamps, resolve the reset helper's DPORT/WDT clock-gate contract, and
observe two normal unmodified SDK greetings with the current ESP8266-only
10% policy, retaining the 3% calibration reference separately.
Our ESP8266 yoRadio build follows that Hello World milestone, with separately
reviewed networking/audio/peripheral boundaries. Matching ESP32 peripheral
names do not establish matching ESP8266 register behavior.

## Scoped fixture and compiler preparation notes

For QOM type names containing dots, such as `esp8266.sar`, use explicit
`-global driver=esp8266.sar,property=<name>,value=<value>` operands. In the
selected tree, compact `esp8266.sar.<property>=<value>` produces an invalid
class warning and leaves the intended option disabled. The
[host1 fixture negative](ESP8266_RF_I2C_HOST1.md) preserves the actual failure;
this is a parser/argument lesson, not evidence about the register callback.

When deriving a thin compiler case from the retained Windows owner, preserve
the complete required manifest schema. In particular its materialized-header
namespace checks still require `baseSourceRoot`, even if only one test TU
will compile. Bind the original namespace authority rather than removing
those guards, and reject an incomplete manifest during preparation.

A read-only model counter inspected after guest stop is not automatically
an atomic observation from an earlier captured UART panic. A guest reset may
clear it in between. Bind the actual compiled source and a strictly framed
completion event, verify order before the relevant rejection/accepted write,
and preserve the actual typed counter separately. Missing generic MMIO fields
stay missing. The [RX qualification](ESP8266_DIG_RX_CONTROL.md) retains the
original negative and composes only its real clean guest evidence; never
manufacture a count, relax a timing gate or replay a passed family for this.

Keep worker/controller exceptions distinct from guest stderr. In the retained
owner family, an inherited worker guard fails in `owner.log` even when the
guest exits zero with empty stderr. Bind the actual stream and failure phase;
an empty guest stderr is not a successful outer controller.
