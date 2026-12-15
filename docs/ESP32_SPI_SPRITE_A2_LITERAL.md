# Sprite A2 SPI investigation, 15 December 2026

[Source and input hashes, commands and bounds](validation/spi-sprite-a2-literal-source-20261215.json).
This checkpoint prepares a host observation only. It changes neither guest nor emulator.
All raw case material, including the plan, remains local in ignored outputs.

## Evidence and branch review

PowerManga `37aac754` records one failed A1/B1/A2 owner. Mode 0 A2 completed
initial menu and began game, then failed at `spi_intr`, line 1023, on
`host->cur_cs == DEV_NUM_MAX`. The guest observer and owner failed even
though QMP cleanup collected zero. A1 and a separately authorized A3
completed all three windows on the same image. No missing A2 windows are
imputed. The retained 5455f7b4 ELF resolves the interrupted context to
the idle path. The unnamed frame remains unnamed. No host or cross-core
ordering was recorded at that failure.

The local inventory covered 40 QEMU and 75 PowerManga branch and
remote-tracking refs, including symbolic aliases. No fetch occurred.
Remote snapshots can be stale. The installed IDF source has no Git history.

* QEMU main and the admitted b9 source `204c719d` use the same classic
  SPI code. The interrupt matrix and transfer timing changes in
  `f630761969` and `0aae49e25d` already precede b9. The C3 IRQ fix
  targets RISC-V. The generic icount change `de4544f0bb` masks a stale
  translation-block invalidation flag. Nothing retained links it to A2.
  The isolated square panel work has separate display tests.
* The only PowerManga lock generator found is `db9e62c`. The retained
  build uses its generated f440987d source exactly once. This addresses
  a pointer reread in the resume path. The cur_cs assertion remains
  open. Other LCD branches change geometry, transfer batching and task
  workload. No verified fix for A2 was found.
* The recorded A1/A2 launch differences are the UART path and QMP port.
  Fixed icount, single-thread TCG, sleep off, native SD, full QOA audio,
  the original card, ROMs and b9 are held fixed for the proposed case.
  These checks do not equate both guest event sequences or host scheduling.

## Probe design

The exact A2 ISR loads `cur_cs` from A2 + 100 into A8 at 0x400841ac.
The comparison branches around the failure path when A8 is six. Otherwise
the first L32R at 0x400841b2 reads 0x400808d0, a pointer to the assertion
expression. A CALL8 at 0x400841be reaches 0x400884b0. Preflight checks the
code, symbols, literal, expression, unique executable L32R reference and
DWARF layout. A debugger read verifies the live code and literal at attach.

The IDF bootloader reads RAM during segment deobfuscation
(`esp_image_format.c`, lines 275–282). The adapter therefore starts a
loopback GDB stub once through the existing QMP at the original engine-ready
check. There is no startup debugger, new healthy polling, stepping or guest
write. The original UART oracle runs first and rethrows its own failures.
An earlier fatal remains a failure without an observation.

At b9, `target/xtensa/translate.c` emits a data load for L32R.
`accel/tcg/tcg-accel-ops.c` installs the GDB read watchpoint on both CPUs.
`target/xtensa/cpu.c` requests stop before access. The data read is
checked independently of instruction fetch in `accel/tcg/cputlb.c`.
This avoids the previous Z1 code-page translation change. Attaching still
pauses the VM and reads on that data page can incur extra host work.
The debug run cannot establish production timing or stability.

A matching RSP read-watch event must join to a debug stop, the named CPU's
exact PC, live code and A8 unequal to six. Each register request explicitly
includes its own CPU index because `monitor/qmp-cmds.c` builds a fresh HMP
context on every call. A2 must match exactly one live bus_driver_ctx entry,
with matching host and lock IDs. Store compared and stopped memory values
separately. Retain only selected registers, bounded typed fields for hosts,
locks, tasks and display, and the existing read-only SPI register whitelist.
No RAM or UART dump enters this repository.

A10 equal to one is compatible with a true bus-lock entry return. A6 equal
to the host plus four times a valid prior device index is compatible with
the completion path. Either can match incidentally. The lock sets in_isr
on entry, so its stopped value cannot establish its previous value. Even
a qualified snapshot may leave skipped completion versus a later overwrite
unresolved. Remove only the owned watchpoint and resume the original
assertion even if a typed field read fails. Unexpected stops and incomplete
captures are separate outcomes. A clean run is bounded non-reproduction.

The 40-second host contract transaction and the one 190-second guest
require separate coordinated releases. No automatic retry, firmware
or emulator patch, hardware action or publication follows from this plan.
