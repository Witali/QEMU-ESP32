# Unchanged HUD candidate SPI replay, 12 December 2026

One explicitly granted original full-functional replay passes all **40/40**
predicates and strict QMP shutdown 0. The controller exits 0 after 239.594 host
seconds, below its unchanged 1,400-second wait. All 28 pinned inputs remain
unchanged. The SPI assertion does not reproduce, so there is no post-fatal
snapshot or ownership witness. The first failed run remains failed and its
cause remains open. No automatic repeat or baseline follows this observation.

[The exact result](validation/spi-hud-replay-20261212.json) records the source,
input/report hashes, original checks, launch equality and cleanup. The earlier
[source-only admission](validation/spi-hud-replay-source-20261212.json) is frozen
at `fd90f4a2cdfdbaf493792d5a17883622ada88618` and remains a historical pre-run
record rather than being rewritten into a pass.

## Original failure and independent source admission

The application source is `bcd429b84b69876247c6f8d5f0aa57d7b0e89744`; its owner's
first-failure receipt is `9011cd7926b15a4a71cada82989b920af2d9fd10`. The candidate
app is 4,084,288 B. Exact ELF SHA256 is
`bf3b57431bc3c4077aa7b3f38bc271d7004eb1763ff47e189ed2f7b10f6e0f64`;
Flash SHA256 is `86329f6ecdb57a3d7f1cd234942f407de7ebcfbce87be5664963aa57bd81b34e`.
The f440 upstream bus-lock snapshot overlay is unchanged.

The first controller failed after 40.641 host seconds at the same
`spi_intr spi_master.c:1023 host->cur_cs == DEV_NUM_MAX` assertion. Last periodic
state was tick 1857 in game level 0; it is not an atomic fault snapshot. Exact
ELF symbol ranges place the interrupted main task in mapped sprite restoration
through `pm_deflate_decode`, `pm_storage_decode_mapped`, `draw_sprite`,
`spaceship_draw` and `update_frame`. Vector/ROM PCs remain unresolved. This
context does not establish decoder corruption, cross-core overlap or a model
defect. Optional addr2line could not start because of Windows loader error 623;
independent pyelftools parsing admitted the ELF, symbols and strict layout.

The first UART already announces reset after its assertion. Its later state
is invalid for pre-fatal ownership. The admitted observer retains the same
rule: known reset/new boot is invalid; absence of a marker is only unproven,
never proof of the preceding interleaving. An assertion alone does not establish
whether cleanup was skipped or another core rewrote state afterward.

## Unchanged replay and limits

The existing strict game-profile observer and supervisor are byte-identical.
The original launcher arguments are cloned with only the fresh state directory
changed. Actual QEMU commands match after normalizing only the UART path and QMP
address: single TCG, fixed shift 3, align off, **sleep off**, compatibility native
SD40, two CPUs, no display, audio backend none. The earlier three-scene
sleep-on controller is not substituted. No pre-fatal QMP polling is added; on
the original fatal predicate the same original QMP connection would stop and
read bounded SPI/lock/task/field state, then rethrow the original error.

This run completes 42 phase checks, 14 guardians and the original progression
chain. All owned Python launchers, supervisor, observer/controller, QEMU and
console helpers, plus their direct children, are absent after terminal in the
elevated process inventory. The host window was released immediately.

No source/model/SDK/firmware/default or installed file is changed. Raw UART,
memory/task snapshots, binaries and generated plans remain ignored/local.
Functional non-reproduction does not establish HUD speed, complete 28-ms output,
continuous audio, ordinary realtime playback, acoustic quality or physical
behavior. No breakpoint, debugger intervention or board action was used.
