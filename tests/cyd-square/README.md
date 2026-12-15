# Same-run SPI frame comparison

This optional validation build handles animated PowerManga gameplay where a
historical PPM or a second VM cannot provide a synchronized reference. It
does not change the production source tree, add a machine property or
require a firmware change. Use one direct square ST7789 with rotation 0.

1. Run `python -B tests/cyd-square/test_wire.py` for host checks. Generate
   a new translation unit with
   `python -B tests/cyd-square/wire.py prepare build/panel-wire.c`.
   Keep the output outside tracked sources. The generator refuses to
   overwrite anything. Record its printed digest.
2. In a separate private validation build, compile that file in place of
   `hw/display/st7789.c` with the same compiler options. Link a separate
   executable. Keep the original object and executable unchanged.
3. Run the standard [panel fixture](../../docs/CYD_SQUARE.md) and use
   the upright VM's private stderr log with
   `python -B tests/cyd-square/wire.py match square/dma-24-stripes.ppm square/qemu-stderr.log --synthetic-gradient`.
   This mode checks the known synthetic pattern instead of the game layout.
4. With a fresh log, capture a full 240×284 game console from this same
   executable and run
   `python -B tests/cyd-square/wire.py match playing.ppm wire.log`.
   Use the same pinned firmware, SD and guest controls as the ordinary
   native check. Store only the sanitized match result and input hashes
   in a report. Do not publish stderr or screenshots.

The observer uses only DC, SPI bytes and transfer lengths before panel
processing. It requires CASET 0–239 followed by RASET for consecutive
ten-row stripes starting at row zero and one 4,800-byte RAMWR per stripe.
It expands the 57,600 MSB-first RGB565 words in input order independently
of the panel framebuffer and records a sequence number and RGB digest.
The matcher requires an exact digest and the game layout. A capture
between stripe updates may have no matching complete frame. Preserve
that result. Never substitute a nearest match or compare a different run.

This checks SPI input against panel output. It cannot establish the
correctness of upstream game rendering, performance or physical hardware.
Use the firmware owner's layout checks for the indexed source and HUD.
