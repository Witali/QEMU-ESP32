# Sprite A2 observation and remaining SPI question

15 December 2026. [Input and command freeze](ESP32_SPI_SPRITE_A2_LITERAL.md).
[Sanitized run receipt](validation/spi-sprite-a2-literal-preflight-20261215.json).

One host-only transaction on `d9fe31944d9e6bd0c7f092235fc34cdad7305ebb`
passed 10/10 contracts and checked all 35 pins, including the actual ELF
and its DWARF fields. It exited zero in 1.446 seconds without a timeout.
The simulated stop, wrong-CPU, partial-read and resume tests used in-memory
doubles. They cannot verify a live watchpoint or establish a past SPI state.

The host-only slot has been returned. A live guest requires a separately
coordinated release of the same frozen adapter and inputs. Neither the A2
failure nor A3's separate non-reproduction is reclassified here.

## A falsifiable source hypothesis

The frozen lock overlay still has a gap between deciding to enable a
background interrupt and performing the enable. The following is a
possible ordering to test, independent of the older null-pointer reread.

1. A caller submits a queued color transfer while holding the SPI bus.
   In the pinned LCD component, `esp_lcd_panel_io_spi.c:405–415` queues
   the transfer and releases the bus. The driver has already requested
   service (`spi_master.c:1247`).
2. With a background bit still set, `acquire_end_core` clears the lock
   bit, computes `invoke_bg` and leaves the critical section
   (`spi_bus_lock.c:478–480`). The enable at line 483 is still pending.
   In ELF 5455f7b4, the release path contains the CALL8 to
   `vPortExitCritical` at 0x40082d53 and an indirect CALLX8 at 0x40082d5a.
3. If the ISR on the other CPU has time to complete the queued work,
   disable routing, clear PEND and leave `in_isr` false before that delayed
   enable, the old decision can reconnect a now-idle source.
   The lock status is atomic. Reconnecting the interrupt is a separate
   operation through `esp_intr_enable` and the interrupt matrix.
4. If a new poll starts before the ISR services that route, the driver
   sets `polling` and writes the device to `cur_cs` before
   `spi_hal_setup_trans` clears TRANS_DONE. A stale high level or the
   completed poll could then satisfy the ISR's first done check. A fresh
   `bg_entry` skips completion and reaches the line 1023 check with a
   device selected.

This ordering requires the relevant release, IRQ and subsequent polling
to overlap as described. The display is registered by the core-0 main
task, and the field service runs on core 1. SD also mixes queued and
polling transfers, so the backtrace alone cannot select the host.
The pinned model uses a level derived from TRANS_DONE and TRANS_INTEN,
updates old and new interrupt routes and normally completes these
transactions synchronously. Host scheduling or virtual time may change
the opportunity for overlap.

Predictions include a polling host, matching device selection, no
remaining REQ/PEND bits (status bits 0–19) and the other core near the
polling path. The sampled register and memory values can differ after the
comparison. An ISR-entry value of `in_isr` cannot be recovered from a
later true value. A compatible snapshot would still need ordering evidence
before attributing the cause or changing the driver. A different host,
an incompatible register state or a pending transaction would redirect
the investigation.

A separately reviewed deterministic check could exercise the exact
release, entry and exit helper bodies at the post-unlock/pre-enable seam
and compare an uninterrupted control. A synthetic schedule can establish
that code permits a sequence. It cannot establish that A2 took it.
No assertion has been weakened and no firmware, SDK, emulator or board
change follows from this hypothesis.
