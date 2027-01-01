# ESP8266 running-SDK internal-I2C reference

This collected reference covers host1/block `0x62`/register 1 in the SDK's
channel setup. It observes genuine SDK operations on the separately identified
ESP8266 and includes restoration of the board's original firmware. The later
[explicit channel-model subset](ESP8266_RF_CHANNEL.md) is qualified against
this software usage, with its unmeasured hardware policies kept separate.

## Source authority and instrumentation

The pinned official SDK's `g_phyFuns_instance` is a 280-byte table. Its offsets
144 and 152 contain external relocations for `rom_i2c_readReg` and
`rom_i2c_writeReg`. The SDK and mask-ROM callback globals are different.
`register_phy_ops` registers another operations pointer and enters PHY
initialization; it must not be treated as a generic PHY-table replacement API.

These are concrete source distinctions, not physical register specifications:

| Pinned ordinary SDK/ROM site | Observed source contract |
| --- | --- |
| SDK `chip_60_set_channel`, `0x402577b8` | Calls the SDK table's write entry for host1/block `0x62`/register 1; its argument comes from SDK state, not a proposed hardware reset constant. |
| SDK `rom_write_rfpll_sdm`, `0x40104934`, and mask ROM `0x400078dc` | Write host0/block `0x63`: register 0 with source constant 7, registers 3/4/5 with the supplied bytes, then register 0 with source constant 23. This is a different bank from host1/block `0x62`. |
| SDK `wait_rfpll_cal_end`, `0x402573c4` | Delays and polls host1/block `0x62`/register 7 bit7, with a bounded retry count. The model must not invent a successful calibration result from this polling code. |

The SDK addresses above identify the pinned ordinary ELF, not the newly linked
diagnostic ELF. In this SDK, the two `rom_i2c_*Reg` symbols have actual IRAM
implementations; their `rom_` names do not make them mask-ROM entry points.
The wrappers preserve these SDK implementations and their locking, rather than
substituting the same-named functions in mask ROM.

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

The [physical reference is now collected](validation/esp8266-sdk-i2c-reference.json):
twenty application checkpoints and 91 complete callback records. The genuine
SDK init/start/stop/deinit calls succeeded. The declared per-key prefix limits
were reached for several keys; their dropped counters remain explicit. The
intact first application record required the predeclared narrow boot-prefix
resynchronization, retaining the original bytes.

A fresh complete 4 MiB preimage preceded programming. The 2 MiB diagnostic
span and untouched upper span were checked. The complete original image was
then restored and checked by device checksum, full readback and persistent
status; serial and all owned processes closed naturally. There was no timeout,
forced cleanup, recovery or input drift. Normal boot was requested afterward;
the restored application's boot was not observed.

The captured prefix records the host1/block `0x62`/register 1 writes and the
SDM callback sequence. It contains no readbacks for register 1 or the SDM
fields. Byte mirroring, zero reset and modeled completion latency remain
explicit assumptions. Raw CPU-cycle samples do not establish timing accuracy
or complete hardware access order. Values and recovery fingerprints remain
local; the public result contains no calibration words or device identity.

The same diagnostic image was subsequently run once on the unchanged collected
QEMU binary. It reaches the app and the same unsupported host1/block `0x62`/
register 1 write. Actual first-panic registers and ELF bytes `d90f` join the
32-bit store at `0x60000d04`, PC `0x40104a72`. The generic invalid-access field
is absent; this address is derived from the actual operands, not invented as a
reported field. The code address differs from the earlier ordinary SDK image
because this diagnostic image was linked separately.

On the board, the wrapped SDK write returns and the complete init/start/stop/
deinit sequence succeeds. QEMU's current subset rejects that command inside
initialization. Its diagnostic collector, QMP/EOF, unchanged inputs and owned
processes all close cleanly. This confirms the implementation boundary; it
does not make QEMU station initialization a pass. There was no new emulator
build or replay of the unchanged Hello World/compatibility graph.

The separately gated [channel/SDM subset](ESP8266_RF_CHANNEL.md) is now compiled
and functionally collected: 87 C methods, 26 controllers, actual ROM SDM
execution and the full original Hello cycle. Its enabled station passes the
register 1 write and reaches read32 `0x600005c8`, PC `0x4025752e`. Assumptions
for unread fields, reset and latency remain explicit. Later host1 register
5/7 reads remain separate from invented RF/calibration success. Association,
DHCP, packets and silicon timing remain unqualified.
