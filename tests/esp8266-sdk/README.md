# ESP8266 SDK example bring-up

For the current checkpoint and next actions, use
[the ESP8266 forward plan](../../docs/ESP8266_PLAN.md). The real ROM/SDK now
accepts the QIO application image, loads all five segments and enters startup;
Hello World/FreeRTOS/countdown/restart remains unqualified. The SDK02 and RAM
component descriptions below preserve the earlier build/test preparation.

The first application target is the official ESP8266 RTOS SDK v3.4
`examples/get-started/hello_world` at
`89a3f254b63819035f65d9c5dcdae8864f1a6a8a`. It is taken from the existing local
SDK used by the yoRadio ESP8266 checkout, not downloaded or installed for this
task. The SDK's unrelated modified I2S example is excluded by exporting the
recorded Git commit. The Hello World application retains its CC0/public-domain
notice and has no code changes; Git's Windows export line endings are recorded
in the exact input hashes. All five local submodules are exported at their
recorded gitlink commits without updating any original checkout.

The immediate sequence is:

1. Compile the separate QEMU ESP8266 machine and its QTest cases.
2. Run the ROM-free synthetic LX106/UART/reset fixture to qualify that base.
3. Compile the real SDK Hello World application in its own output directory.
4. Inspect its ELF/image entry, segments and startup dependencies before a
   separately bounded, network-free emulator attempt.

An SDK example is not a self-contained UART program. `hello_world_main.c`
uses chip/flash queries, FreeRTOS delays and restart. SDK `startup.c` loads
segments from the flash-mapped image, initializes the heap and newlib, starts
the scheduler, and performs clock/GPIO/MAC initialization before `app_main`.
At the original SDK02 preparation stage the QEMU prototype lacked flash/cache
mapping and an explicit ROM loader; those have since been added and tested.
Neither fabricated ready-register values nor host replacements for SDK APIs
are part of this example test. A failed startup must be retained as a specific
compatibility result, not reported as a successful SDK boot.

The selected build profile is 80 MHz and full 32-KiB instruction cache, which
the SDK derives as 32 KiB of IRAM. `SOC_IRAM_SIZE` is a hidden derived Kconfig
symbol; `SOC_FULL_ICACHE=y` selects the matching profile. The application code
is unchanged. CPU clock, image layout and console are checked against the
actual built configuration before any run.

SDK02 is a compiler-only capsule under `.build/sdk-hello02`. It uses existing
Python, CMake 3.13.4, Ninja 1.9.0 and Xtensa LX106 GCC 8.4.0, at most four jobs
and 900 seconds in a hidden private Windows Job assigned before resume. Optional
Git discovery is disabled in the source export, and `version.txt` identifies
v3.4; submodule identity is verified during preparation instead of permitting
CMake to initialize or download anything. Outputs and temporary files stay
inside the new capsule. Source, worker, owner and tool hashes are checked; no
flash, OTA, COM, radio, host-audio or firmware deployment command is included.

SDK01 is retained as an unexecuted preparation snapshot. Source review found
that its attempt to set the hidden IRAM-size symbol did not select the intended
cache profile. SDK02 corrects that configuration selection before compilation.
No earlier output is overwritten. This is not a compiler or emulator failure.

The [SDK02 frozen plan](../../docs/validation/esp8266-sdk-hello02-plan-20261227.json)
and [machine implementation review](../../docs/ESP8266.md) record exact identities
and the current execution state. Separate compiler resource assessment and
functional-run notification apply to these finite cases. The next radio task
remains deferred until the SDK boundary is understood.

## Smaller SDK source-component example

`printf/` supplies a small CALL0 RAM entry, linker layout and application for
the SDK's original `components/esp8266/source/ets_printf.c`. That SDK C file is
compiled unchanged. Its documented `USING_NEW_ETS_VPRINTF` implementation and
UART0 register definitions provide the actual guest-side formatting and MMIO
output; no host-side SDK or ROM function replacement is used. Standard library
helpers, if needed, come from the existing LX106 toolchain without the ROM
linker aliases. The fixture has no SDK/FreeRTOS startup, flash image or mask ROM.

This source-component test is a distinct smaller milestone, not the unmodified
FreeRTOS Hello World example. It should print a greeting and exercise decimal,
signed, padded hexadecimal, string and percent output, then publish a mailbox
marker. The same complete output is required after a system reset. It makes no
claim about physical UART baud timing, cache-controller behavior or SDK tasks.

Collected on 27 December 2026: the RAM source-component fixture compiled and
passed exact formatting/UART output twice across system reset. See
[the compiler receipt](../../docs/validation/sdk-printf05-20261227.json) and
[the functional receipt](../../docs/validation/sdk-printf-run01-20261227.json).
The unmodified full SDK example remains a separate target. SDK02 stopped at
CMake's missing output `sdkconfig` check; SDK03 seeded that generated output
but failed on Windows path escaping. SDK04 used forward-slash CMake paths and
[produced the ordinary SDK ELF/image and bootloader](../../docs/validation/sdk-hello04-20261227.json).
Its nested bootloader build exceeded the declared aggregate compiler-job limit;
that resource failure is recorded separately from the successful products and
must be corrected before another full build.

The [first stock-ELF diagnostic](../../docs/validation/sdk-hello-run01-20261227.json)
was rejected before execution: entry `0x402109b0` lies in flash-mapped IROM,
which the initial IRAM/ROM-only direct loader does not support. UART stayed
empty. No full SDK boot pass follows from the compiler or component result.
