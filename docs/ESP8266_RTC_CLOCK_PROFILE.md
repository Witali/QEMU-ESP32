# ESP8266 SDK RF-init RTC software profile

This is an explicitly approximate software-facing subset at `0x60000710`.
It is enabled only by the existing `rtc-power-approx` option. It does not
implement an analog clock tree, PLL lock, SAR conversion or radio readiness.
ESP8266 documentation takes priority over ESP32 implementations; matching
peripheral names do not establish a shared register contract.

## Source-bound operation

The unchanged official SDK station image reaches `chip_v6_rf_init +0x71`,
PC `0x40257cb9`. Checked linked instructions load `0x60000710`, read the word,
OR with `0x02000000` and write it back. The preceding admitted model word is
`0xf0000000`, so the source-derived next word is `0xf2000000`. This derivation
is distinct from sampling the live CPU's write-data register.

The [retained ROM review](validation/esp8266-rom-rtc710-20261230.json) adds
independent source context: `rom_sar_init` sets bit 25, `rtc_enter_sleep`
writes zero, and `rom_phy_reset_req` clears bits 26 through 29 while preserving
bit 25. The annotated listing identifies the five checked access instructions.
Names alone do not establish their physical effects or dynamic invocation by
the station image.

## Deliberate model boundary

The candidate adds only the named `SDK_RF_INIT_CLOCK_PROFILE` value to the
existing opt-in retained-word allowlist. Strict/default behavior remains a
transaction error. Unrecognized values, invalid widths and unaligned accesses
remain errors. Existing profiles and the model's software-reset retention
contract remain unchanged.

The stored word generates no clock change, ready indication, RTC-counter
adjustment, interrupt, power-state transition or CPU reset. This is **our
approximation**, not a hardware specification. In particular, accepting this
SDK word does not implement every possible bit-25 RMW over arbitrary words.

## Physical reference and its limits

A finite UART ROM-loader experiment changed only bit 25 with a masked write,
then restored its original state before requesting a normal boot reset.
Readback matched the requested change; the other bits of the word and CPU
clock-selector readback were unchanged, and the RTC counter advanced in both
observations. Restoration and serial closure completed without a separate
recovery process. Raw words and the recovery journal remain local and ignored.

This is one loader-state observation. It does not establish a power-on value,
SDK/radio-state behavior, a SAR clock frequency or ADC conversion behavior.
Serial command overhead prevents treating the counter samples as a calibrated
frequency comparison. A reset request is not proof of a subsequently booted
application. The protocol uses the documented
[ROM READ_REG/WRITE_REG commands](https://docs.espressif.com/projects/esptool/en/latest/esp8266/advanced-topics/serial-protocol.html),
with no Flash commands, RAM upload or stub loader.

## Qualification status

The private RTC and C-test units compiled and both native products linked
successfully. The new 66th C case **passed**. It checks strict
rejection, the SDK RMW sequence, idempotence, rejected neighboring fields and
access sizes, counter/phase/IRQ/power-line independence, and model reset
retention. All eighteen compatibility controllers passed with the new Xtensa
emulator and C-test executable; seven unchanged full-build products, including
RISC-V, were explicitly retained rather than rebuilt.

The [collected qualification](validation/esp8266-rtc-clock-profile-20261230.json)
also passes the unchanged full Hello World cycle: eleven +/-2% delays, two
ordered ROM entries and two greetings. The maximum absolute virtual-delay
error remains 0.039983%; no clock frequency was rescaled.

Both previously fixed RF-input station profiles pass the old RTC boundary and
collect their next actual fault: a 32-bit read of `0x600005a0`, PC `0x40257cf2`.
Only the fresh SDK flash copy's NVS sector `0x9000` changes. Clean diagnostic
collection is distinct from Wi-Fi initialization, association, DHCP and packet
exchange; all of those network goals remain open. Earlier default-profile and
setup/panic negatives remain retained. Installed runtimes are unchanged.
