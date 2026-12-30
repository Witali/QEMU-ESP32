# Physical official-SDK station checkpoint plan

Status: **finite comparison completed after explicit resumption**. The
[collected outcome](ESP8266_PHYSICAL_WIFI_CHECKPOINTS.md) preserves twenty
physical and six QEMU checkpoints, the original strict framing negative and
separate offline recovery, and verified full original-firmware restoration.
All serial/compiler/guest ownership is closed. The proposal below records the
scope used for that experiment; it is not admission for another physical run.
The earlier pause and volatile-bit ROM-loader reference remain historical
evidence, distinct from the running Wi-Fi-driver observation.

## Intended comparison

Use the official station example from ESP8266 RTOS SDK revision
`89a3f254b63819035f65d9c5dcdae8864f1a6a8a`, with explicitly documented UART
instrumentation. Keep the SDK libraries and actual Wi-Fi calls intact.
This will be a **diagnostic derivative**, not an unmodified-example claim.
Do not patch ROM calls or return fabricated driver/connection success.

The latest emulator passes the full Hello World cycle and reaches a 32-bit
read of `0x600005a0`, PC `0x40257cf2`, in both fixed RF-input station profiles.
The [RTC profile result](validation/esp8266-rtc-clock-profile-20261230.json)
retains that boundary without accepting Wi-Fi initialization or networking.

## Proposed UART checkpoints

1. Application entry, then before and after NVS/event-loop initialization.
2. Immediately before and after `esp_wifi_init`, with its real return value.
3. Before and after station mode/configuration selection and `esp_wifi_start`.
4. Station-start, disconnect and IP event callbacks, with a fixed record cap.
5. Bounded wait completion, then actual stop/deinitialization and final marker.

At each point, sample only the small source-reviewed set needed for this
comparison: `0x60000710`, `0x600005a0`, `0x600005e8`, CPU selector
`0x3ff00014`, and WDEV counter `0x3ff20c00` bracketing the sample. Give these
addresses neutral SDK-context names where their physical meaning is unknown.
Review the safety/side effects of each read before freezing the experiment.
Do not probe arbitrary registers, OTP, device identifiers or random-data words.

Read the words before printing. Records must include phase and actual API
status, with ordinary always-on validation. A multiregister sample is not an
atomic hardware snapshot. UART output perturbs execution and cannot establish
unobserved analog timing or a calibrated counter frequency.

## Firmware and data boundary

Use fixed synthetic network parameters and preserve the example's WPA2 policy.
Never obtain real credentials from an existing NVS image or configuration file.
Prefer RAM-only Wi-Fi configuration after checking the pinned SDK API contract;
document that deliberate harness change and any bounded wait/retry changes.
An absent test AP means an expected connection failure, not a successful
association. Real AP/connection qualification is a later explicit scope.

All physical UART, register words, current firmware/preimage and recovery data
remain local in ignored task outputs. Logs may contain device/network details;
do not commit, push or relay them, or private recovery fingerprints. Publish
only reviewed source and sanitized limits/results. Do not open the other board.

## Finite preparation and execution gates

1. On explicit resumption, prepare a fresh source/tool/argv capsule. Reuse the
   existing read-only SDK components and established one-compiler build owner;
   the proposed scope is six sequential compile/archive/link/package commands,
   one compiler and a 300-second active-worker bound, not a full SDK rebuild.
2. Replace the retained composition helper's required `assert` bounds check
   with ordinary explicit rejection **in the fresh copy only**. Preserve the
   old station source/products/evidence. Check overlap, invalid offsets and
   output range, including optimized Python, before executing the composer.
3. Qualify actual ELF/image/layout products and bounded UART parsing before
   physical installation. Existing station packaging uses DIO/40 MHz and a
   2 MiB image; that is not evidence of the connected board's Flash geometry.
4. Freeze a separate physical protocol/preimage/restore case. Reconfirm the
   user-bound ESP8266 port and exclusive ownership, actual Flash geometry,
   write spans, upper-span preservation and a trustworthy current preimage.
   Never assume that an old backup is the present installed image; do not
   overwrite or publish any retained backup.
5. Review exact programming, verification, observation and restoration bounds,
   durable recovery state, first-negative handling and recovery after actual
   owner/Job closure. Preserve the current firmware before modifying Flash.
   Coordinate the actual paced window and obtain normal tool approval.
6. Collect the finite observation, restore and verify the preimage, close all
   serial/process ownership, and distinguish requested reset from observed
   firmware boot. If recovery is not verified, stop further device work.
7. Compare ordered physical checkpoints against a separately frozen emulator
   run of the **same diagnostic image**. Differences are observations, not an
   automatic reason to copy a physical word into a reset default or fabricate
   clock, calibration, ready/valid, IRQ or connection behavior.

None of these pending steps is an execution admission. The full application
goal and [roadmap](ESP8266_APPLICATION_ROADMAP.md) remain incomplete.
