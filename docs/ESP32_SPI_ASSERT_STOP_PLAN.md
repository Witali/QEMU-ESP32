# Selective-LZ4 SPI assert-call observation

Source preparation: 2026-12-12. **Target execution was not released at source freeze.** A later explicit single-case handoff and its bounded instrumented non-reproduction are recorded in the [separate result](ESP32_SPI_ASSERT_STOP_RESULT.md). This adds a host adapter and pure fake-transport contracts; it changes no firmware, model, SDK, existing controller or existing observer. [Pinned source/input receipt](validation/spi-assert-stop-source-20261212.json).

The unchanged application source is `cbe64592e0a33c27d8fb2b8e33d1225beb7e5354`; its selective-LZ4 99-group image failed the original full functional suite at `spi_intr`, `spi_master.c:1023`, `host->cur_cs == DEV_NUM_MAX`. ELF SHA-256 is `b271ffbd6b04eeab7463e5e6ee2c970ce4d3a78bc9a9d43e5afe0e525a9496d5`. Original failure and earlier finite A/B/C non-reproductions remain separate. The saved failing UART already announces reset, so that file cannot establish pre-fatal ownership. A data/layout timing change is a possible trigger, not an established cause.

## Exact trigger and scope

In this ELF, `spi_intr` spans `0x40084270..0x400843c7`. Its failed-condition branch reaches the three-byte `CALL8` at **`0x4008431e`, bytes `25 2f 04`, target `__assert_func` at `0x40088610`**. The source-line entry at `0x4008430c` is deliberately excluded because healthy ISR execution also reaches it. The adapter checks the function range, instruction bytes and decoded relative target before admission, then verifies both stopped CPU PCs and instruction bytes at the actual stop. The signed 18-bit CALL8 displacement is decoded using the pinned Xtensa ISA encoding in `target/xtensa/core-esp32/xtensa-modules.inc.c`.

The preserved model is executable `b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf`, source `204c719d65cdc8892dcbd2143a9d217d89a6c104`. At that source, `accel/tcg/tcg-accel-ops.c` installs Z1 execution breakpoints as CPU `BP_GDB` metadata; no instruction bytes are replaced. This instrumentation can perturb execution timing and is not a physical hardware witness.

One future invocation uses the original full functional controller and exact original image/media/arguments: two CPUs, single TCG, fixed shift 3, align off, **sleep off**, compat SD, headless, audio none. Only the state directory changes. The actual child additionally receives `-S -gdb tcp:127.0.0.1:<case-local-port>`; constructed original and actual child argument vectors are saved separately. While initially paused, the adapter sends `?` and the one exact `Z1,4008431e,3`. Guest execution begins only after the original controller has constructed its original QMP client. There is no breakpoint fallback, stepping, guest call, memory write, register/PC write or healthy-ISR breakpoint.

## Capture and original failure

All controller and capture requests use the **same original QMP connection**, serialized by one lock. No healthy-guest QMP polling is added. At the one exact stop, the existing bounded reader captures both CPUs, normal internal DRAM/DWARF-bound SPI hosts, bus locks, task names and application field/transfer state first. The adapter then permits only these side-effect-free stored SPI readbacks, at SPI2 `0x3ff64000` and SPI3 `0x3ff65000`: offsets `0x0`, `0x28`, `0x38`, `0x100`, `0x104`, `0x108`. I2S and arbitrary MMIO reads are forbidden. Preflight requires exact structure sizes 136/96/64/112/40/120 bytes and field/symbol bounds.

The separate `assert-stop/spi-assert-stop.json` describes the pre-CALL8 phase. The unchanged reader also emits its legacy `spi-post-fatal.json` filename/flag; that historical label does not describe this earlier stop and must not be used to infer a post-panic phase. `trigger.json` records exact-trigger qualification independently from capture completeness. UART reset markers retain the original invalid/unproven ownership rules. Even a verified stop does not reconstruct the preceding cross-core interleaving or prove which SPI ownership path caused the assertion.

After a verified trigger, the adapter removes only its Z1 and resumes into the original assertion. It retains and rethrows the original controller fatal exception, including when capture fails. Later UART fallback capture has its own directory and cannot overwrite the earlier snapshot. QMP shutdown exit zero cannot turn a firmware failure into a pass. No-hit, bootstrap error, instrumentation error, incomplete capture and original firmware failure have separate outcomes. Even a clean original report is described only as **bounded instrumented non-reproduction**, with `firmware_pass_claimed=false`.

The controller/body ceiling is 1,400 host seconds; owner ceiling is 1,410 seconds including cleanup. Capture is bounded to 15 seconds; the owner reserves at most 10 additional seconds for owned-tree cleanup. Bootstrap is bounded to 10 seconds inside the body ceiling. Every process handle is recorded locally. No automatic repeat, baseline case, model change, SDK build, board action or publication follows.

## Prepared commands and validation boundary

The ignored plan is `.build/spi-lz4-assert-source-01/plan.json`; it pins 22 files and selects fresh ignored output `.build/spi-lz4-assert-01`. Local absolute paths, raw logs, binary inputs, complete argument vectors and captured memory remain local. The committed receipt contains only source identities, hashes and scope.

Preparation-only command (no target):

```text
<pinned IDF Python> -B tools/observe_spi_assert_stop.py --plan .build/spi-lz4-assert-source-01/plan.json
```

The separately authorized pure transaction is bounded externally to 35 seconds (within the 40-second grant):

```text
<pinned IDF Python> -B tools/test_spi_assert_stop.py
```

It uses fake RSP/QMP/socket/process objects; real socket creation and process launch are forbidden inside the tests. Source freeze precedes that single transaction. Pure transport tests cannot establish actual GDB bootstrap, breakpoint behavior, race reproduction, captured firmware ownership or physical correctness. The future target command adds `--execute` to the preparation command **only after an explicit exclusive target handoff**.

The single authorized transaction after source commit `8dc80b040a289c62c5a169393b643b31f7815ded` passed **18/18** contracts, exit zero, with no timeout; all 22 pinned files were rehashed unchanged. [Exact sanitized result](validation/spi-assert-stop-pure-contracts-20261212.json). Actual ELF adapter preflight, GDB bootstrap and target execution were unrun and unreleased at that checkpoint; their later single-case result is kept separately. No firmware acceptance follows from these pure tests.
