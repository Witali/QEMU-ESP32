# ESP8266 application bring-up plan

Updated 27 December 2026 after the human requested completion of the current
stage, a saved forward plan, and a commit/push of this topic branch.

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
| Build and regressions | [Build01](validation/esp8266-cache-allocation-build01-20261227.json) and [Smoke01](validation/esp8266-cache-allocation-smoke01-20261227.json): no warnings, nineteen C qtests/all thirteen controller cases passed, complete unchanged pins and natural final Job zero. |
| Stock SDK execution | [Trace12](validation/esp8266-rom-trace12-20261227.json): real second-stage loader prints QIO/40 MHz/2 MiB and the correct partition table, with no CPU exception. It then rejects the application header read through SPI. |
| Immutable inputs | Official SDK v3.4 `89a3f254b63819035f65d9c5dcdae8864f1a6a8a`; retained ROM SHA-256 `32f199bf10da9a08c6c4e1b556b29c7606656b8a6d04e4f17d5afa74e5d98c68`; SDK04 flash SHA-256 `3c38300d559ce618ad82266c1ad5617b7b2838d9ab6e423aaa679b6c86ae02ad`. |
| Outstanding limitations | Full Hello World/FreeRTOS/countdown/restart and yoRadio have not passed. ROM diagnostics still require the explicit default-off `rom-zero-clear` experiment. Existing-model integration regressions are due. |

The earlier SDK04 product exists, but its nested bootloader build exceeded
the declared aggregate four-job bound. Preserve that resource nonconformance
and all first negatives; a product pass does not qualify the whole batch.

## Next: correct the ROM SPIRead path

The human additionally requires correct flash reads in ordinary SPI, DIO and
QIO modes. Acceptance must cover mode-dependent command/address/dummy phases,
QE behavior, different addresses and lengths, and boundary crossings; reaching
one SDK marker does not qualify these modes.

1. Use a fresh finite diagnostic capsule with the same ROM, SDK flash and
   candidate. Record the actual SPI frame and W0 buffer for the factory header
   at `0x10000`, plus status/QIO-enable state, address and dummy phases. The
   image's first eight bytes there are `e9 05 02 10 b0 09 21 40`.
2. Compare that frame with the supplied ROM and the existing unchanged SSI NOR
   contract. Trace12 leaves SPI ADDR `0x08010000`; determine the actual cause
   of the mismatch rather than assuming the image is invalid.
3. Add an independent device regression for that exact transfer shape and
   offset. Require byte identity between controller output, cache mapping
   and the original readonly image, with no SDK/image patch or host ROM hook.
4. Correct the ESP8266 frontend or its instance configuration where the
   contract proves necessary. Shared NOR changes require a separate contract
   review and existing-controller regressions. Keep unsupported transfers
   visible and preserve readonly program/erase enforcement.
5. Build the changed TUs once in a fresh frozen case, run the device/controller
   suite, then repeat stock SDK startup. Record the next actual boundary.

Prepared correction after Trace12: the supplied ROM `Enable_QMode` sets
CTRL.bit22 (literal `0x00400000` at ROM `0x40000414`), then calls
`SPI_write_status` with `0x0200`. The frontend previously transmitted one
status byte and lost Winbond SR2.QE. Dedicated WRSR now selects one or two
bytes from RD_STATUS according to that control field. The shared NOR device,
ROM and image remain unchanged. The twentieth C test prepares the real ROM
status sequence, one-byte SR2 preservation and two-byte QE clearing, plus
252 exact-data transfers: seven control profiles, six offsets and six lengths
across SPI/fast/DOUT/DIO/QOUT/QIO and disabled-FASTRD selection. All 64 buffer
bytes are checked after every transfer, including untouched tail bytes.
Compilation/collection remains due before calling the correction validated.

## Then: reach the application and qualify FreeRTOS

1. Verify the real loader accepts the app image, loads each segment to the
   intended RAM/flash mapping, and transfers control to its entry point.
   Correct missing peripheral behavior from official SDK/TRM/ROM evidence;
   do not replace SDK services or introduce an alternative interpreter.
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
