# ESP8266 explicit RF-channel I2C byte subset

The separately enabled `esp8266.sar` property `rf-i2c-channel-approx`
advances the official station example past its host1/block `0x62`/register 1
write. It defaults off and also requires the existing clock and host1
approximations. It models a narrow software interface, not radio hardware.

The later [SDK channel-control word](ESP8266_RF_CHANNEL_CONTROL.md) advances
the following `0x600005c8` read. Its physical-reference and 90-method results
are a separate source/product checkpoint from the original result below.

## Evidence and limits

The retained official SDK's `chip_60_set_channel` writes host1/block `0x62`/
register 1. SDK `rom_write_rfpll_sdm` and the genuine mask-ROM function at
`0x400078dc` instead write host0/block `0x63`: register 0 with source constant
7, registers 3/4/5 with caller-supplied bytes, then register 0 with source
constant 23. These are distinct banks; matching RF names do not establish an
ESP32 or ESP32-S3 register contract.

The [collected running-SDK board reference](ESP8266_I2C_REFERENCE.md)
confirms wrapped SDK writes and the SDM callback sequence. On the board, the
write returns and genuine init/start/stop/deinit succeed. On the previous
QEMU model, the same diagnostic image rejects the register 1 write. This
joins the implementation boundary without assigning a physical reset value.

The bounded physical prefix contains no register 1 or SDM-field readbacks.
Direct ROM calls and quota-dropped operations are outside its coverage.
Therefore **byte storage/readback, zero reset and 1000 virtual ns completion
remain our approximations**, explicitly documented in the model source.
No calibrated frequency, lock, RF-ready, calibration result, IRQ, clock or
CPU-reset effect is created. Later host1 register 5/7 reads remain rejected.

## Model contract

The new option adds register 1 to the separate host1/block `0x62` bank and
adds host0/block `0x63` registers 0/3/4/5 with independent byte storage. Host0
retains one command, busy owner and timer across its legacy block `0x77` and
the new block `0x63`. A pending command cannot be replaced by another bank.
Register 0 writes accept only the two SDK/ROM source constants 7 and 23;
that whitelist is a software subset, not a complete silicon specification.

The existing width, alignment, reserved-bit, read-payload and busy-rejection
rules remain in force. Reset cancels the pending host0 transaction and clears
both backing banks. Host1 retains its independent timer. With the new option
off, or either prerequisite absent, no new register is admitted.

QTest discards the memory transaction result before replying. Its rejection
tests establish survival and nonmutation; source/dispatch joins establish
the configured transaction error. They do not prove physical bus-fault delivery.

## Collected functional result

The [saved-data result](validation/esp8266-rf-channel.json) joins the actual
new SAR/board/C-test compilation and two products. Recompiling the board is
necessary because its SoC state embeds the enlarged SAR device state.

All 26 compatibility controllers pass, including 87 unskipped ESP8266 C
methods, existing ESP32/C3/S3 tests, native RGB/GDMA and corrected receive
checks. The previous 84 C method bodies are preserved. Three new methods
cover prerequisite combinations, bank/busy isolation, errors, reset and
preservation of clock/IRQ behavior.

The new component executes the unchanged mask-ROM SDM function with a supplied
RAM callback table and three declared synthetic caller bytes. Two passes
produce two SDM, twelve write and ten read entries. Each pass completes eleven
bus operations and zero host1 operations, with the expected SDM bytes and
the independent legacy-bank byte. Its host-requested component reset is
separate from the SDK restart qualification.

Unchanged stock Hello World completes eleven delays within +/-2%, two ordered
ROM entries and two greetings, without a host-injected reset. Saved accepted
UART LF timestamps give 999600.170 to 1000228.245 microseconds per nominal
second; maximum absolute virtual error is 0.039983%. This is not host-wall or
silicon timing calibration.

With earlier profiles retained and the new option off, the station diagnostic
preserves panic PC `0x4010481a` and an absent generic invalid-access field.
With it on, an actual register 1 write completes after the RX write. The next
observed failure is **read32 `0x600005c8`, PC `0x4025752e`**. The first-panic
base register and exact SDK bytes `4803` independently identify
`l32i.n a4, a3, 0`, matching the present generic read record. This is not an
observed host1 register 5/7 failure.

Both station diagnostics close naturally with QMP/EOF, no collection errors,
input drift, timeout or forced cleanup. Only sector `0x9000` in each private
guest Flash copy changes. Initialization, association, DHCP and packet
exchange remain unaccepted. No new physical operation occurred in this model
qualification; the previously restored board and installed runtimes are unchanged.

The frozen compatibility manifest retains an unused inherited advisory
`maxTopLevelCommands=18`; its actual plan and explicit controller count are
26. The collector records that metadata distinction. A local collector import
path error was corrected before saved-data assessment, without replaying a
guest or modifying any frozen case.

That next `0x600005c8` read/RMW is now covered only by the later explicit
profile linked above, with measured ROM-loader readback distinguished from
its assumed reset/input policy. Do not substitute zero/all-ones or RF-success
status merely to advance initialization. A network frontend and our actual
yoRadio handoff remain separate work.
