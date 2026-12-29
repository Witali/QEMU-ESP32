# ESP8266 delay diagnosis: retained pause checkpoint

The human paused this work on 28 December 2026 before the proposed comparison
was launched. On 29 December the human explicitly resumed timer diagnosis and
delegated the acceptable accuracy. The [active roadmap](ESP8266_APPLICATION_ROADMAP.md)
selects +/-2% for fresh corrected one-second tests and exact affected counter
unit checks. The old prepared comparison remains withdrawn and never run;
new experiments require new frozen cases. No timing correction is claimed yet.

## First resumed execution: observation-tool negative

The first new comparison stopped before `cont` and before ROM execution. Its
`qom-get` of `qtest-clock-period` was rejected in the actual TCG guest. The
property is conditionally registered under `qtest_enabled()` in
`hw/core/clock.c`; availability in accelerator-qtest component tests did not
prove availability in this TCG observation.

The first profile failed; the second profile was never run. All frozen inputs
stayed unchanged, there was no owner timeout or remaining Job descendant, and
this result establishes no timer frequency, delay or reset conclusion. The
failed evidence is retained. A new, separately frozen correction removes only
the unavailable QOM getter and uses the already bound SDK accumulated CCOUNT,
kernel ticks/microseconds, DPORT state, WDEV and accepted UART virtual timestamps.
The emulator, SDK algorithm, clocks, +/-2% target and bounds stay unchanged.

## Completed and published stage

The main owner verified publication at `68b97dacb3eb0218800d19fa1aba71a29d291afe`:
the experimental model, fresh two-system build/four-chip compatibility tests,
and the ESP8266-only +/-10% SDK delay-observation policy. All eleven saved
intervals pass that policy; the original +/-3% negative remains immutable.
Normal SDK application reset and complete Hello World/yoRadio remain open.
Installed/consumer runtimes and physical firmware were not changed by this
diagnostic stage. The physical board still has the earlier SDK test image;
its original Flash backup remains read-only and private locally.

## Confirmed source facts

- WDEV_COUNT_REG at 0x3ff20c00 is the observer's clock. Our model derives it
  from QEMU virtual nanoseconds at one tick per microsecond.
- FreeRTOS schedules its tick through CPU CCOUNT/CCOMPARE, independently of
  that observer. SDK04 uses the nominal 80 MHz / 100 Hz divisor (800,000 CPU
  ticks); ESP8266 DPORT supplies the model's 80/160 MHz clock input.
- In the inspected SDK `port.c`, `xPortSysTickHandle` reads elapsed CCOUNT,
  resets CCOUNT to zero and programs the next divisor. Partial-tick lateness
  can therefore be discarded when advancing the kernel tick count.
- In `accel/tcg/icount-common.c`, fixed `sleep=on` incorporates elapsed host
  waiting time; `sleep=off` advances directly to the next virtual deadline.
- The existing interrupt log prints cached `env->sregs[CCOUNT]`; it is not an
  independent live-frequency sample. Its small values do not prove a fast
  or slow counter.

The SDK source/map authority is the retained SDK04 ELF
`a2ab4342d07f549a27d3c02f543a590fe1bca3711812af2d874507fdaa02f7f4`.
Its map locates `xPortSysTickHandle` at 0x40100810, `_xt_tick_divisor` at
0x3ffe8888 and `g_esp_ticks_per_us` at 0x3ffe8010. Runtime values at those
addresses have **not** been sampled in the proposed comparison.

## Hypothesis and exact resume step

Host-wakeup/IRQ-service lateness combined with per-tick counter reset is a
candidate explanation for the approximately +6.7% mean-midpoint delay skew.
It is not proven, and no oscillator frequency has been adjusted to fit it.

One paired diagnostic capsule is preserved locally, **NEVER RUN and withdrawn**,
not an admitted future launch. Its private preparation identifiers and artifacts
are excluded from this publication. It binds the
qualified emulator code `2ed030225d`, unchanged SDK/ROM, existing accepted-LF
virtual timestamps and read-only CPU-clock/divisor observations. Only
`sleep=on/off` varies; maximum one VM, two 18-second/4 MiB profiles, private
90-second owner. It patches no guest, clock or model.

On explicit resumption, first review the exact pins, parser/clock observation
contract, fresh outputs and current resource window. Then collect the first
bounded result without an implicit retry. Compare direct virtual UART-line
intervals, runtime divisor/clock values and the retained WDEV brackets before
attributing any percentage to timer frequency or proposing a chip-local fix.

See [counter-scale sources and calibration limits](ESP8266_WDEV_TIMER.md) and
the [saved-data policy reassessment](validation/esp8266-delay-policy-20261228.json).
