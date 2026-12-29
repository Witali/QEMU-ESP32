# ESP8266 delay diagnosis and corrected validation profile

The human paused this work on 28 December 2026 before the proposed comparison
was launched. On 29 December the human explicitly resumed timer diagnosis and
delegated the acceptable accuracy. The [active roadmap](ESP8266_APPLICATION_ROADMAP.md)
selects +/-2% for fresh corrected one-second tests and exact affected counter
unit checks. The old prepared comparison remains withdrawn and never run.
The controlled comparison below localizes the excess delay. The new helper
profile passes its fresh +/-2% timing qualification. The later
[restart qualification](ESP8266_RESTART.md) also proves the complete SDK cycle;
the timing-only/reset-negative checkpoint below remains historical evidence.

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

## Collected controlled comparison

The [actual two-profile comparison](validation/esp8266-sleep-timing-20261229.json)
used the same qualified emulator, SDK ELF/flash and ROM, with only the icount
sleep mode changed. Both guests collected normally; all frozen inputs stayed
unchanged and the owner Job reached zero without timeout or cleanup.

| Profile | Eleven one-second intervals | Mean error | +/-2% |
| --- | --- | --- | --- |
| `shift=3,sleep=on` | 1.055315..1.082174 s | +6.814623% | Fail |
| `shift=3,sleep=off` | 0.999600..1.000228 s | +0.017009% | Pass, 11/11 |

Both profiles selected DPORT clock control 0, SDK ticks-per-us 80 and tick
divisor 800,000. In the host-sleep profile the sampled kernel advanced 1,100
ticks over 11,747,985 accumulated microseconds, about 10,680 us per serviced
tick instead of 10,000. The source explains how fixed icount can import host
idle-wakeup lateness, while the SDK resets CCOUNT and discards a fractional
kernel tick when advancing the scheduler. The controlled mode difference
localizes the observed excess to this host-paced virtual idle/interrupt path;
no oscillator or emulated counter frequency was rescaled.

Kernel fields were sampled separately while the CPU ran. The accelerated
profile's cross-field aggregate span is visibly inconsistent and cannot prove
an exact frequency. Accepted UART LF timestamps provide the timing result;
read-only snapshots remain intrusive, non-atomic diagnostic evidence.

Normal application reset is false in both runs. The first invalid read remains
DPORT `0x3ff00018`, PC `0x401049e9`. Neither a complete Hello World cycle nor
yoRadio is accepted by this timing comparison.

## Corrected SDK validation profile

`test_esp8266_sdk_hello.py` now explicitly requests `sleep=off` and the existing
default-off UART timestamp property. Its +/-2% decision joins every completed
UART line to the model's accepted-LF virtual timestamp, checks clock/order/
countdown integrity, and evaluates all eleven delays. Old WDEV polling brackets
and their 10%/3% reference remain separately labeled diagnostics. A timing pass
cannot override a failed application restart or panic.

The generic ROM trace defaults remain `sleep=on`, timestamps off; existing chip
clocks, emulator binaries and installed/consumer runtimes are unchanged. This
is a deterministic virtual-time validation correction, not wall-clock pacing,
CPU-cycle calibration or a claim that Windows host wakeups became exact.
`python -B tests/unit/test-esp8266-sdk-observer.py` passes ten pure observer tests
covering bounds, missing/reordered data and false full-cycle acceptance.
Reassessment of saved data reproduces both profile results.

## Fresh corrected SDK-cycle result

The [fresh stock SDK check](validation/esp8266-sdk-hello-2pct-20261229.json) runs
the committed helper source `8b98fd325c` and reproduces all eleven intervals:
999,600.170..1,000,228.245 us, mean +0.017009%, all within +/-2%. UART/timestamp
join, guest QMP quit/EOF and unchanged-input guards pass.

The full-cycle controller correctly exits **1**: only one greeting is observed,
panic text is present and normal application restart is false. The first fault
is still the DPORT read at `0x3ff00018`, PC `0x401049e9`. The QEMU process exits
0, all Job descendants collect naturally, and no timeout or cleanup occurs.
This qualifies the virtual-delay correction, not a complete Hello World cycle.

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

## Historical hypothesis and withdrawn first proposal

At the paused checkpoint, host-wakeup/IRQ-service lateness combined with per-
tick counter reset was an unproved explanation for the approximately +6.7%
mean-midpoint skew. The controlled comparison above is the later evidence;
no oscillator frequency has been adjusted to fit either observation.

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
