# ESP8266 RTC 0x60000740/744: source and emulator review

Reviewed 28 December 2026 at task checkpoint `efea25d9aa74`. This is a
read-only investigation of the existing startup boundary, without a new
emulator implementation, compiler, guest, firmware download or physical test.

## What functions establish

The unchanged official RTOS SDK v3.4 object and retained disassemblies bind
these software operations. Literal addresses were checked in the original
ELF sections; symbol names alone are not used to assign a register.

| Function / context | 0x60000740 | 0x60000744 | Established fact and limit |
| --- | --- | --- | --- |
| `sleep_opt_bb_on_8266`, normal RTC initialization | Write 0 | Write 0 | Both words participate in this startup profile. Zero writes do not establish reset values or a no-op hardware effect. |
| `sleep_opt_8266(p0, p1, p2)` | Write 0 | Write p0 | Separate profile arguments write p2 to 0x60000700 and p1 to 0x60000710. This does not specify the hardware meaning of those arguments. |
| `pm_sleep_opt_bb_off` through `pm_sleep_opt` | Write 0 | Write 4 | The BB-off wrapper selects the first argument 4. |
| `pm_sleep_opt_bb_on` through `pm_sleep_opt` | Write 0 | Write 0 | The corresponding BB-on wrapper selects 0 instead. The value difference is associated with a baseband/sleep profile; the physical effect of bit2 is not independently established. |
| `system_deep_sleep_instant` | Write 0xffffffff | Write 0x20 | These are the actual official SDK stores during deep-sleep preparation. They do not establish which written bits exist or act. |

In `phy_sleep.o`, section `.text2.260` literals at offsets 0/4/8/12 are
0x60000740/744/700/710. Instructions at 0x18/20/28/30 store zero/a2/a4/a3,
respectively. In `.text2.242`, literals at 8/12/16 are 0x60000740/744/700;
the zero store at 0x91 and argument store at 0x9c establish the BB wrapper
association. `.text2.245` and `.text2.246` select a2=4 and a2=0 before the
relocated call to `pm_sleep_opt`. These are software observations, not a
register specification or a newly executed guest path.

The useful hypothesis is that these are sleep/power/baseband profile words.
The available evidence does not distinguish independent flags from an encoded
mode field in 0x744. In particular, values 4 and 0x20 do not prove that bit2
means a particular domain's power-down and bit5 means another domain's
power-up. The 0/0xffffffff writes to 0x740 provide even less field separation.
Readback, write-one behavior, reserved-bit masks, reset/retention, transition
timing and downstream clock/reset/IRQ effects remain unknown.

## Actual implementations in other emulators

Current branch refs were resolved through public GitHub API reads before
fetching the selected source files. No repository was cloned or fetched into
the task's Git history, and none of this code was imported into QEMU.

| Implementation and exact revision | Treatment of 0x740/744 and relevant RTC status | Source/license boundary |
| --- | --- | --- |
| [OSLL QEMU](https://github.com/OSLL/qemu-xtensa/blob/eed6eaf5e92aa88d0c6c43339702be89647fb442/hw/xtensa/esp8266.c#L629), `xtensa-esp8266`, eed6eaf5e92a | `esp8266_rtc_write` has an empty switch: writes are ignored. Reads of these offsets return zero. Offset 0x28 returns a fixed 1. RTC state has no modeled power fields. | Old QEMU board API; board file has a BSD three-clause header, the QEMU tree also has its GPL COPYING. No behavioral donor for these words. |
| [gschorcht QEMU](https://github.com/gschorcht/qemu-xtensa/blob/afdb2baa7a0779a07186a93f8e95f5be2d6c86d0/hw/xtensa/esp8266.c#L666), `xtensa-esp8266`, afdb2baa7a07 | Same RTC approach: ignored writes, zero fallback reads and a fixed status 1 at offset 0x28. | Related historical QEMU implementation, not independent silicon evidence. Same per-file license review boundary. |
| [digitake](https://github.com/digitake/esp8266-emulator/blob/c4c840d59b6081c01cab56c6079fc089243c294d/src/soc.c#L543), `main`, c4c840d59b60 | `peri_write` stores these words in `peri[]`; `peri_read` returns that storage. Reading 0x728 additionally ORs in 1, independently of an RTC operation completing. No power/clock effects for these words. | MIT independent CPU/HLE emulator. A compatibility shortcut does not establish hardware completion behavior. |
| [esp8266js RTC](https://github.com/wokwi/esp8266js/blob/c7945c38012dd11a2b36190296ec64ff96ac69fa/src/peripherals/rtc.ts) and [base class](https://github.com/wokwi/esp8266js/blob/c7945c38012dd11a2b36190296ec64ff96ac69fa/src/peripherals/base-peripheral.ts), `main`, c7945c38012d | The subclass does not handle these offsets or override writes. The base class stores/reads bytes in a zero-initialized DataView. RTC offset 0x28 returns a fixed 1. | MIT independent TypeScript simulator; this repository does not establish hosted-product support or RTC silicon semantics. |
| [emulators.org source](https://emulators.org/emulator/esp8266/src/xtensa-esp8266.js), SHA-256 cd0edce41777f91814d983f40a2106f54b26f4ec217024df5555fea431195944 | The default `periWrite`/`periRead` store/read these words in `peri[]`. Reading 0x60000728 ORs in 1 to allow initialization to continue. Radio/clock windows are explicitly described as HLE stubs. | Source header claims public domain/CC0. No immutable repository revision was exposed; the retrieved bytes are hash-bound. ROM/HLE and firmware assets were not downloaded or executed. |

These checks found no independently justified implementation of the two
registers' power/clock effects. Other emulators reaching an application through
constant status or RAM-backed MMIO does not qualify those effects in this
model. Our existing real RTC comparator/IRQ subset remains separate.

## Public documentation and reconstructed SDK sources

The [official FAQ](https://docs.espressif.com/projects/esp-faq/en/latest/software-framework/system.html#does-esp8266-have-a-detailed-register-manual)
points to the [TRM appendix](https://documentation.espressif.com/esp8266-technical_reference_en.pdf).
The retrieved document is version 1.7, 111 PDF pages. Its appendix covers GPIO,
SPI, UART and timers; it supplies no field description for these two addresses.
Searching its text for either full address found no match. This is a finding
about that document, not a claim that no unpublished description exists.

The [community memory map](https://github.com/pfalcon/esp8266-re-wiki-mirror/blob/b2bd0963f40aa263cd27d9d356c412d5d38bc9da/Memory_Map.mw)
still marks the 0x60000740..764 range unknown. The
[esp-open-rtos header](https://github.com/SuperHouse/esp-open-rtos/blob/503e66a500419e8863998b7ea784c5e26a7a5f7c/core/include/esp/rtc_regs.h#L44)
names the words `_unknown40` and `_unknown44`. Its
[reconstructed deep-sleep function](https://github.com/SuperHouse/esp-open-rtos/blob/503e66a500419e8863998b7ea784c5e26a7a5f7c/open_esplibs/libmain/user_interface.c#L382)
first writes 4 to the second word, then uses 0xffffffff/0x20, agreeing with
the broad software sequence. It does not explain the bits. Its libphy sleep
file contains no implementation of the missing helpers. The project has
BSD licensing; no source was copied into our model.

[pvvx's reconstructed deep-sleep code](https://github.com/pvvx/esp8266web/blob/0de8a993c04ea6c8dfdef391dd1a1e7fec6466da/info/libs/main/user_interface.c#L613)
uses 0xfff rather than the official local SDK's 0xffffffff for 0x740 and
0x20 for 0x744. This older recipe does not prove a twelve-bit writable mask
or explain the discrepancy. Its libphy file lists the missing helper names
but does not implement them. Root license metadata is Unlicense; it does not
settle every copied SDK file's provenance. No reuse is selected.

Community IRQ labels are not imported: our separately established ROM-backed
ENABLE/CLEAR/STATUS binding remains authoritative for the current model.

## Next usable evidence

Source `70609b9402a0` connects the documented GPIO0..15 wake-enable bit10 and
low/high level modes 4/5 to a private RTC wake input. The RTC accepts the
official GPIO/timer selections 4/8. First eligible source wins; status bit0
and a cause encoded like the enable are declared model policies. CPU halt/deep-sleep
reset and GPIO16 wake are not implied. A held pad level can complete a new
request; GPIO status writes/acknowledgements are not physical wake levels.

To exercise the rest of the SDK reset sequence, the existing opt-in
approximation adds only the observed analog/pad profiles: 0x748 accepts
0/0x20302020, 0x74c accepts 0/0x20500000, 0x75c/760 accept 0/7; 0x758/764/780,
0x794/798/79c and 0x7ac/7b0/7b4 accept zero only. Holes 0x750/754 and other
values remain errors. The first two words are our hypothetical four-byte
restoration counts, adding their sampled sums to the real recovery timer
when a nonzero 0x700 profile is selected. Their normal pair adds 256 RTC ticks.
The other words are retained/zero-only profile subsets without a physical
RF/pad effect claim. None supplies a forced-ready value or patches the SDK.

[The GPIO/source audit](validation/esp8266-rtc-gpio-wake-source-review01-20261228.json)
binds the official headers, `esp_sleep.c` level checks and exact reset-tail
literals. [Build01](validation/esp8266-rtc-gpio-wake-build01-20261228.json) and
[Smoke01](validation/esp8266-rtc-gpio-wake-smoke01-20261228.json) passed 39 C
tests and all retained SPI/controller cases. [Trace23](validation/esp8266-rom-trace23-20261228.json)
traverses those profiles and two actual SDK timed recoveries of 300/556 ticks,
then first faults at SAR/internal-I2C clock control 0x60000d40, PC 0x40229616.
The linked `rtc_init_clk` helper reads that word, clears bits3:2, sets 8 and
calls `change_bbpll160_sleep`; physical field meaning remains unestablished.

The human subsequently authorized implementing our approximate interpretation,
with an explicit source comment that it is not verified hardware behavior.
The candidate adds opt-in `-machine esp8266,rtc-power-approx=on`; its default
remains the strict unsupported boundary. This is a changed modeling authority,
not newly discovered silicon evidence. Source `89499ad4e28e` passed
[33 C tests and the retained component regressions](validation/esp8266-rtc-power-approx-smoke01-20261228.json).
[Trace21](validation/esp8266-rom-trace21-20261228.json) passes the two preparation
writes and first faults at 0x60000700, PC0x40228166. The SDK has not reached the
timed power request; full application and hardware behavior remain unqualified.

Only the observed profile values are admitted: 0/0xfff/0xffffffff at 0x740,
and 0/4/0x20 at 0x744. Full aligned word reads return the stored profile;
other values and partial writes fail. Zero cold state and digital-reset
retention are our policies. Profiles are sampled when a new timed RTC request
starts. Nonzero 0x740 selects abstract analog-off; nonzero 0x744 selects
abstract baseband-off. Mid-request writes prepare the next request. Cancel or
the existing real comparator restores the abstract domains; preparation alone
cannot complete a wake request or assert an interrupt.

The private RTC `power-state` outputs expose analog-on, baseband-on and
sleep-active at indices 0/1/2. They describe an abstract power state; no RF,
PLL settling, CPU halt or deep-sleep reset is modeled by these lines. The
0x20 profile is therefore only deep-sleep preparation intent. No forced-ready
status, ROM/SDK patch or implementation from another emulator is introduced.
Other RTC power/clock words and full SDK startup remain separate work.

Source `c79c8faa8f00` extends the same opt-in approximation to 0x700 power
profiles 0/0x800000/0x800050/0x800070/0x19c06a, inferred two 12-bit wait counts
at 0x70c and retained 0x710 profiles 0/0x50000000/0xd6000000/0xf0000000.
The named SDK helper selects 0xc8064 or 0x3203c at 0x70c; its reset tail uses
0x640c8. Our chosen counter split and RTC-tick units are not measured hardware.
A nonzero 0x700 profile enables a second virtual timer after comparator expiry;
the delay is the sum of the two sampled counts. The wake cause/status/IRQ and
abstract domain restoration occur only after that timer. Cancellation/rearm
must remove its stale deadline; digital reset retains the phase. Zero 0x700
selects no extra delay. Profile writes during a request affect the next one.
0x710 has profile/readback only, without a CPU or PLL-frequency claim.

The actual SDK `pm_wakeup_opt` also reads/modifies 0x7a8 before it sets the
wait profile. The approximation admits its observed zero pad word only;
nonzero values and GPIO wake remain unsupported. This is a declared limited
model, not an inferred GPIO wake specification. The `chg_lslp_mem_opt_8266`
helper packs a RAM variable; its later memory fields address DPORT 0x3ff00008/
1c, not RTC 0x700/710. Similar-looking offsets must not be transplanted.

[The source/literal audit](validation/esp8266-rtc-clock-source-review01-20261228.json)
records those distinctions. [Build01](validation/esp8266-rtc-clock-approx-build01-20261228.json)
and [Smoke01](validation/esp8266-rtc-clock-approx-smoke01-20261228.json) passed
35 C tests and all retained 252-transfer SPI/seventeen controller cases.
[Trace22](validation/esp8266-rom-trace22-20261228.json) observes the real SDK
comparator at 1606 and approximate restoration completion at 1906, then first
faults at GPIO wake selection 0x60000718. This qualifies the tested model
policy and actual software path, not physical PLL lock or complete startup.

Static analysis can recover the software profile table above, additional
read/modify/write masks and call ordering. It cannot uniquely identify hidden
hardware semantics when several possible circuits produce the same observed
software accesses. The next useful source must describe or observe effects:
readback/reset/retention, valid fields, transitions and their clock/reset/IRQ
consequences. Any owned-chip observation remains a separately authorized and
coordinated physical case; no such access is granted or performed here.

[The exact review receipt](validation/esp8266-rtc-web-review01-20261228.json)
records revisions, source hashes, literal audit and limits. The existing
[RTC startup map](ESP8266_RTC_BRINGUP.md), [Hello World checklist](ESP8266_HELLO_WORLD_STATUS.md)
and full Hello World then yoRadio objective retain their prior acceptance
criteria. No model behavior, installed runtime or other chip was changed.
