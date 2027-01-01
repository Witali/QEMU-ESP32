# ESP8266 internal analog I2C approximation

Current application status: source `bd6b73e239` passes the complete unchanged
SDK Hello World cycle, including eleven +/-2% virtual delays and normal ROM
re-entry/second greeting; see the [current checklist](ESP8266_HELLO_WORLD_STATUS.md).
The earlier component/trace checkpoints below retain their original limits;
analog/PLL behavior remains explicitly approximate and is not silicon-qualified.

The human authorized an explicitly labeled approximation of undocumented
startup registers. `rtc-power-approx=on` now also selects the private SAR
`clock-approx` property. Both default to false. Source `22786a5a4b` passed
[Build01](validation/esp8266-analog-i2c-build01-20261228.json) and
[43 C tests plus retained regressions](validation/esp8266-analog-i2c-smoke01-20261228.json).
With the later prepared-comparator correction, source `5a1cb285d2` passed
46 C tests, 252 SPI reads and seventeen controller cases. Stock Trace29
executed eleven I2C operations, completed PLL-path recovery and changed only
the first NVS sector in a private flash copy, then faulted at `0x3ff21014`.
At that historical checkpoint the greeting was unreached; complete SDK acceptance remains open.
It changes only ESP8266 sources and tests. Existing ESP32/C3/S3 analog models,
shared Xtensa, clocks and SSI devices are untouched.

## Evidence and limits

The retained, byte-verified ROM establishes this software interface:

| ROM function / instruction | Checked operation |
| --- | --- |
| `rom_i2c_readReg`, `0x40007268..0x40007299` | Writes block plus register address, polls busy bit25, returns bits23:16. |
| `rom_i2c_writeReg`, `0x400072d8..0x4000730a` | Packs the data byte and write bit24, writes and polls busy bit25. |
| Both address calculations | Literal `0x40003f54` is `0x60000a00`; effective MMIO is base + `0x300` + `host_id * 4`. |
| `rom_i2c_readReg_Mask`, `0x4000729c..0x400072d4` | Calls function-table offset144, shifts by lsb and masks the inclusive field width. |
| `rom_i2c_writeReg_Mask`, `0x4000730c..0x40007379` | Calls table offset144 to read, merges only the requested field, calls offset152 to write. |

The write-bit literal at `0x400040bc` is `0x01000000`. No ROM bytes, SDK
functions or table entries are patched. The SDK's official
`components/esp8266/include/esp8266/rom_functions.h` declares the four byte
arguments of `rom_i2c_writeReg`; its ROM linker file binds the same addresses.

The original SDK04 ELF first faults at `rtc_init_clk +0x2a`, PC `0x40229616`,
reading `0x60000d40`. Its subsequent operation is `(word & ~0x0c) | 8`, then
`change_bbpll160_sleep`. The original `libphy.a` object `.text2.136` calls
function-table offsets152/156 with the following block/host/register pairs.
Those arguments establish a bounded candidate, not physical field meanings
or proof that every branch has executed.

| Host ID / address | Block | Accepted byte registers |
| --- | --- | --- |
| 0 / `0x60000d00` | `0x77` | 15, 24, 28 |
| 2 / `0x60000d08` | `0x6a` | 8 |
| 4 / `0x60000d10` | `0x67` | 1, 2, 4 |

The community [memory-map research](https://github.com/pfalcon/esp8266-re-wiki-mirror/blob/master/Memory_Map.mw#i2c-registers-0x60000dxx)
corroborates the ROM command packing and host4 BBPLL use, while explicitly
labeling several analog meanings as presumptions. Its host14/`0xd50` entry
does not follow the ROM address formula and is not adopted. The official
[I2C FAQ](https://docs.espressif.com/projects/esp-faq/en/latest/software-framework/peripherals/i2c.html)
describes external ESP8266 I2C as GPIO software; this internal analog interface
is a separate mechanism. No third-party implementation code is imported.

## Our declared model policies, not verified silicon behavior

- Only aligned 32-bit transactions at the three listed hosts are admitted.
  Other hosts, blocks, registers, reserved command bits and read commands
  carrying nonzero data fail without modifying state. The guest cannot set
  the readonly busy bit.
- Each host has independent byte storage, initially zero, with a separate
  virtual timer. A valid command sets busy immediately and completes after
  **1000 virtual ns**, independent of host speed and CPU frequency. Writes
  take effect on completion; reads sample the stored byte on completion.
  A busy host rejects another command without replacement or queuing.
- These zero defaults, latency, host independence and byte-storage behavior
  are our approximation. They do not establish an analog bus clock,
  arbitration, power-domain coupling, physical register defaults or RF output.
- `0x60000d40` accepts only profiles 0, 4 and 8, initially 0, as a retained readback
  latch until digital reset. Bit names, actual clock routing and a PLL lock
  signal are unverified and are not fabricated. The existing DPORT CPU clock
  remains the source of the CPU's modeled 80/160 MHz selection.
- Digital reset cancels pending transfers and clears all candidate state;
  analog retention across real digital resets remains unqualified. The
  independent `rom-zero-clear` option alone still admits only zero writes at
  `0x60000d48`; selecting both it and the power approximation additionally
  admits the SDK's observed bit-0/bit-1 sequences (values 0..3) as an explicitly
  approximate readback latch. Both controls remain required; all other bits and
  partial writes fail without mutation. The bit-0 SDK sequence name does not
  establish an EVM measurement, ready/data result, IRQ, clock or reset effect.
  The [fresh qualification](validation/esp8266-sar-station-20261230.json) passes
  59 C tests and the full Hello World cycle. Station startup then reaches the
  separate unimplemented data read at `0x60009800`.
- No ready/calibration bit is forced, and no RF/radio or external GPIO I2C
  compatibility is claimed. Strict mode continues to reject these accesses.

The finite qualification must cover exact busy deadlines, byte readback and
masked writes, host/block isolation, malformed and partial accesses, reset
cancellation, all retained ESP8266 cases, then one unchanged SDK04 ROM trace.
The later Hello World qualification is linked above; yoRadio, radio and physical
analog/PLL accuracy remain open.

The later [host1 control-byte successor](ESP8266_RF_I2C_HOST1.md) is separately
in preparation. The SDK/ROM formula also admits odd host IDs; the earlier
three-host table describes this model's qualified subset, not a hardware
restriction to even IDs. Host 1 must use distinct storage from the old array
slot for host 2. Its proposed four block-`0x62` byte fields, synthetic policy
and new runtime gates do not change the historical qualification above.
