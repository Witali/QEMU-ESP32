# ESP8266 physical reference measurements

## Current route: UART and RAM probes

Use the physical ESP8266 as a reference when the official documentation and
bound SDK/ROM do not establish a register contract. The current route is the
existing UART connection: ROM-loader register reads, followed where necessary
by small, separately reviewed programs uploaded to RAM. UART register access
is not a JTAG halt/step interface.

Freeze the exact probe source, tool/protocol commands, allowed addresses,
outputs, duration and single serial owner before a run. Start with read-only
observations. Any register write or RAM execution needs its own concrete
review, including the affected clock/reset domains and recovery to the
existing firmware. Do not write Flash, access another board, read device
identifiers or exercise RF merely to inspect a peripheral register.

Record the observation condition: ROM download loader, RAM probe, running SDK,
external reset or application-requested restart. A loader snapshot is not a
power-on reset specification. Readback alone does not establish a field's
side effects. Repeat observations and vary one field at a time; compare the
same stimulus, register state, IRQ and counter boundaries with the emulator.
Keep counter ticks, virtual time and host UART arrival time distinct.

Retain raw captures locally. Publish only reviewed, non-identifying behavior
summaries. In source comments, distinguish official definitions, actual
measurements on the tested board and **OUR APPROXIMATION**. State unresolved
bits, timing precision and reset/retention limits explicitly. A measured
subset must not be described as the complete silicon contract.

After reconnecting boards, do not treat a previous COM number or USB-UART
adapter description as a current chip-family binding. Use one coordinated
owner and a minimal ROM-family check before a target-specific transaction;
preserve the normal-boot reset request and actual serial closure separately.
Family classification does not verify the board wiring, installed firmware
or a current preimage. Reconfirm those independent gates before any authorized
programming/reference-and-restore case, and never probe a separately owned
candidate concurrently.

## Possible later route: external JTAG using an RP2040 Pico

The ESP8266 JTAG signals use GPIO12/TDI, GPIO13/TCK, GPIO14/TMS and GPIO15/TDO.
Third-party ESP8266/LX106 debug ports exist, including
[Sysprogs' ESP8266 OpenOCD port](https://github.com/sysprogs/esp8266-openocd)
and its [connection/debugging tutorial](https://visualgdb.com/tutorials/esp8266/openocd/).
These are evidence for an alternative investigation route, not qualification
of our board, host tools or adapter combination. Espressif's
[ESP-Prog guide](https://docs.espressif.com/projects/esp-iot-solution/en/latest/hw-reference/ESP-Prog_guide.html)
states official JTAG-debugging support for ESP32, while serial programming
also supports ESP8266.

A Raspberry Pi Pico/RP2040 can generate JTAG using its GPIO/PIO. For example,
[pico-dirtyJtag](https://github.com/phdussud/pico-dirtyJtag) implements a USB
JTAG cable as a port of the original
[DirtyJTAG project](https://github.com/dirtyjtag/DirtyJTAG). The standard
Raspberry Pi Debug Probe firmware is oriented toward
SWD; its [JTAG feature request](https://github.com/raspberrypi/debugprobe/issues/44)
was still open when checked on 29 December 2026. SWD support or successful
JTAG programming of an FPGA does not establish ESP8266 CPU-debug support.

Before adopting this route, verify that one host OpenOCD build supports both
the chosen Pico probe protocol and the ESP8266/LX106 target. We have **not
tested Pico + ESP8266**. Check the exact firmware pin map, 3.3 V signal levels,
common ground, reset wiring and shared peripheral pins. GPIO15 is also a boot
strap; the adapter must preserve the required boot level. A CH340 UART bridge
does not provide these four JTAG signals.

JTAG can halt the CPU and disturb watchdog, interrupt and timer behavior.
Automatic watchdog feeding, interrupt suppression and reset-on-connect must
be recorded or disabled as appropriate before using a trace as a reference.
No Pico firmware, host tool installation, new wiring or JTAG run is part of
the current UART-based investigation.
