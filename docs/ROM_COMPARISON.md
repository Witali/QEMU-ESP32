# Local ROM listings and reviewed PBUS comparison

These are navigable assembly listings of ROM files already retained in this
repository, not recovered original C source. Each supplied byte is checked
against its instruction/data row. Linear decoding also interprets literal
pools, strings and tables as instructions; byte coverage does not prove that
every row is executable or every function boundary is known.

| Chip / local image | Complete listing | Supplied bytes | Address mapping used by QEMU |
| --- | --- | ---: | --- |
| ESP8266 LX106 | [Annotated ROM](rom/esp8266-rom.annotated.txt), [symbol index](rom/esp8266-rom-functions.md) | 65,536 | `0x40000000`; see [ESP8266 provenance](ESP8266_ROM.md) |
| ESP32 LX6, PRO image | [Annotated ROM](rom/esp32-pro-rom.annotated.txt) | 455,722 | `0x40000000`, DROM aliases the portion at offset `0x60000` |
| ESP32 LX6, APP image | [Linear ROM](rom/esp32-app-rom.annotated.txt) | 455,722 | Same CPU-local mapping; the two source images have different hashes |
| ESP32-S3 LX7, rev0 image | [Annotated ROM](rom/esp32s3-rom.annotated.txt) | 393,216 | `0x40000000`, DROM aliases the portion at offset `0x40000` |

The ESP32 images contain 3,030 fewer bytes than the board's `0x70000` IROM
region. The listings cover the supplied files, without reconstructing their
absent tails. Linker names come from the existing Espressif SDK tables;
they have no function/data type and have not all been revision-validated.
The S3 PBUS exports are six-byte literal-load/jump veneers. Their verified
in-ROM targets receive explicit `__literal_jump_target` aliases so decoding
starts at the actual entry. Those aliases are derived, not official names.

## Reviewed software sequence

| ROM | `rom_pbus_force_test` entry | Command word | Status word polled until bit31 clears |
| --- | --- | --- | --- |
| ESP8266 | `0x4000747c` | `0x60000594` | `0x600005a0` |
| ESP32 PRO | `0x400043c0` | `0x60006094` | `0x600060a0` |
| ESP32-S3 | `0x40005de4` → `0x40035acc` | `0x60006104` | `0x60006110` |

In all three reviewed bodies, software writes a packed command, waits while
the status word is negative as a signed 32-bit integer, then clears command
bit1. This supports a related PBUS software structure. It does not establish
equal field layout, reset values, operation latency, interrupt behavior or
physical RF/clock behavior across chips. ESP8266 documentation and actual
ESP8266 instructions take priority over these analogies.

The following is a reconstructed **access subset**, with comments. It is not
the original function signature or a complete implementation of its packing:

```c
/* Analytical pseudocode only. prepared_command stands for the earlier
 * argument-packing instructions, whose physical field meanings are unknown. */
write32(PBUS_COMMAND, prepared_command);
while (read32(PBUS_STATUS) & UINT32_C(0x80000000)) {
    /* ROM waits here. The hardware transition and latency are not specified
     * by this loop; an emulator must not manufacture success from it. */
}
write32(PBUS_COMMAND, read32(PBUS_COMMAND) & ~UINT32_C(2));
/* Bit1 is cleared by software. Its hardware purpose is not proven here. */
```

The retained official ESP8266 RTOS SDK `89a3f254` also uses `0x600005a0`
in `chip_v6_rf_init` at `0x402581c2..0x402581d3` in the diagnostic ELF:

```c
/* Reconstructed exact SDK RMW, not a hardware register specification. */
word = read32(0x600005a0);
word = (word & UINT32_C(0xe0ffffff)) | UINT32_C(0x1c000000);
write32(0x600005a0, word);
/* Sets bits24..28 to 0x1c; preserves bits29..31 and bits0..23.
 * In particular it preserves the ROM-polled bit31. */
```

The local board reference has two post-start/wait samples consistent with
that SDK field and a clear bit31. These are contextual observations after
SDK activity, not cold-reset or PBUS completion specifications. Raw board
words, private UART and firmware backups are deliberately excluded.
`rom_pbus_rd` uses the separate packed-data base `0x600005a4`; a shared PBUS
name does not make that data region equivalent to the status word.

The later [synthetic ESP8266 transfer subset](ESP8266_PBUS_TRANSFER.md) uses
the checked packing and alias geometry in a default-off register-file model.
Its component fixture executes the unchanged mask ROM force/read functions
and repeats after reset, with six force and ten read entry traces in total.
Mirroring writes into the five-word window and zero modeled wire latency are
explicit assumptions; these tests do not establish physical RF data or imply
the same implementation for ESP32/S3. The listings retain every original
instruction/data row; the register-index prose now states the checked packing
and unknown physical mirroring rather than a stale implementation status.

## What the existing QEMU models implement

This review concerns the selected local tree, not every external QEMU fork.
Xtensa LX106/LX6/LX7 and the C3 RISC-V CPU execute instructions; these MMIO
semantics belong to the SoC devices rather than CPU instruction decoders.

| Existing model | Source-bound finding | Reuse boundary for ESP8266 |
| --- | --- | --- |
| ESP32 | No dedicated PBUS command/status handler found for the ROM's `0x60006094/a0` pair. [Analog I2C](../hw/audio/esp32_analog_i2c.c) handles different command offsets `0x0c/0x10`; its APLL completion bit is block `0x6d`, register3, bit7. | Device structure can be informative; neither that APLL completion nor its reset values specify `0x600005a0`. |
| ESP32-S3 | The ROM uses `0x60006104/110`; no dedicated PBUS handler found in the selected [SoC](../hw/xtensa/esp32s3.c). Its OpenCores Ethernet device does not emulate these RF registers. | Retain the verified ROM analogy, without importing absent hardware behavior. |
| ESP32-C3 | [Radio compatibility banks](../hw/misc/esp32c3_radio.c) map FE at `0x60006000`, length `0x1000`. Offsets `0x104/110` fall through to ordinary stored-word readback; writes store the value and reset clears the arrays. FE offsets `0x07c/174` have separate fixed read values. | This is not a PBUS busy/completion engine or evidence that C3 uses the same register field. Its generic write acceptance is broader than the reviewed ESP8266 sequence. |

C3 also has a separate [Wi-Fi frontend](../hw/net/esp32c3_wifi.c). Packet,
descriptor and interrupt contracts would need their own ESP8266 review before
reuse; none is established by the PBUS word comparison. A similarly named
`RFRX_PBUS_PU` field in C3 RTC control is at a different register and does not
identify the ESP8266 word's bits24..28 or its polled bit31.

## Reproduction and license boundary

[The offline helper](../tools/disassemble_local_xtensa_rom.py) wraps each raw
file in an unmodified ELF payload, invokes the supplied chip-specific GNU
objdump with `-d -z -w`, rejects missing/overlapping/changed bytes and applies
only encoding-checked [ESP32](rom/esp32-pbus-review.json) or
[S3](rom/esp32s3-pbus-review.json) comments. It downloads nothing and runs no
guest code. Use `--rom`, `--symbols`, `--objdump`, `--chip`, `--out` and optional
`--annotations`; the output directory must not exist. Input/output hashes and
tool versions are retained in [the generation record](rom/esp32-rom-listings.json).
The APP listing intentionally has no reviewed PBUS annotations.

The local ROM files retain their existing upstream provenance and rights;
these listings do not relicense them under QEMU's GPL. Espressif separately
publishes ROM ELF files and explains their object-form license in
[esp-rom-elfs](https://github.com/espressif/esp-rom-elfs). That statement is not
an authentication or a license reattribution of these differently named
local raw images. No new ROM download or installed-runtime change is made.
The original symbol-table conditions and the more limited ESP8266 blob
provenance remain applicable.
