# ESP8266 running-SDK internal-I2C reference

The current station boundary is host1/block `0x62`/register 1 in the SDK's
channel setup. An uncompiled channel-model candidate is not hardware evidence.
The next reference observes genuine SDK operations on the separately identified
ESP8266 and restores the board's original firmware after the test.

## Source authority and instrumentation

The pinned official SDK's `g_phyFuns_instance` is a 280-byte table. Its offsets
144 and 152 contain external relocations for `rom_i2c_readReg` and
`rom_i2c_writeReg`. The SDK and mask-ROM callback globals are different.
`register_phy_ops` registers another operations pointer and enters PHY
initialization; it must not be treated as a generic PHY-table replacement API.

The optional [main derivative](../tests/fixtures/esp8266-sdk-station-checkpoints/station_i2c_main.c)
retains the preceding diagnostic station body. Its four phase wrappers invoke
the real init/start/stop/deinit operations once, preserving arguments and return
status. The [I2C observer](../tests/fixtures/esp8266-sdk-station-checkpoints/i2c_trace.c)
uses link-time wrapping of the two external SDK functions. It forwards to the
original SDK implementations, including their existing interrupt locking and
busy loops. It neither patches ROM nor adds register commands/readback.

The selected targets are host0/block `0x63`, registers 0/3/4/5, and host1/block
`0x62`, registers 0/1/4/5/7/10/11. Each target has separate first-eight read and
write quotas, with explicit dropped-operation counters. The maximum is 176
records, occupying 5632 bytes plus counters. Read results are actual callback
return bytes; a write record carries its argument, not an invented readback.
Other targets and direct ROM operations are outside this observation's coverage.

Callbacks and their logging helpers must be in IRAM, with records in DRAM.
There is no UART or allocation inside these callbacks. The journal is printed
after Wi-Fi stop/deinit. Short interrupt masking protects the journal only;
it is released before calling the real SDK function. Instrumentation still
perturbs execution. Raw CCOUNT samples wrap and do not establish elapsed time,
PLL lock, RF calibration or a CPU frequency.

## Finite validation sequence

1. Compile the diagnostic derivative offline against the retained official SDK
   components. Inspect the final ELF table relocations, original SDK callee
   bodies, wrapper calls, IRAM/DRAM placement and memory budget. Compilation
   alone does not qualify a board image.
2. Freeze one sole-owner transaction on the freshly family-bound ESP8266 port.
   Read a new complete local Flash preimage, verify its device checksum and
   durable bytes, and arm the restoration journal before any programming.
   Stop if the declared Flash geometry or family does not match.
3. Program and verify only the declared diagnostic span; check the untouched
   upper span. Run the bounded official station derivative with fixed synthetic
   configuration. Require successful API checkpoints and a complete, typed
   I2C frame. Preserve truncation counts and any first negative.
4. Restore the complete original preimage, compare the full readback and device
   checksum, check persistent status, then request normal boot and close serial
   ownership. A reset request is distinct from observed application boot.
   Conditional restore-only recovery may start only after actual owner Job zero.
5. Compare call order, phases, actual returned bytes and repeated accesses with
   the exact QEMU image. Do not turn board-specific calibration data into reset
   constants. An observed write without a later read does not prove mirroring;
   an observed nonzero status does not prove a ready-bit specification.

Raw UART, preimages, calibration values and recovery fingerprints remain local
and ignored. Publish only sanitized relationships, limits and source evidence.
The [decoder](../tools/esp8266_i2c_trace.py) rejects malformed, incomplete,
out-of-order, duplicate, over-quota and inconsistent frames. Its nine synthetic
controls pass ordinary and optimized Python; these are not physical results.

At this checkpoint, the seven-stage offline build passed with unchanged inputs
and natural process closure. Final ELF inspection joins both original SDK
callee instruction streams and their literals, all seventy callback fields
(only the two declared wrappers differ), direct forwarding calls, IRAM code
and literals, DRAM storage, and the composed image layout. A first inspector
comparison rejected a relocated SDK format-string pointer; its successor
compares the exact bounded string bytes, preserving that earlier mismatch.
Twelve mocked transport/restoration controls also pass in both Python modes.

The new firmware has not run on a board. No new physical behavior, association,
DHCP, packets or silicon timing is qualified. Final protocol/restore review and
the actual coordinated board transaction are pending.
