# Single music-off SPI observation

Source checkpoint, 12 December 2026. The original application component
controller is wrapped without editing its helper, fatal predicates, launch,
firmware, SDK or QEMU model. `SOURCE.json` binds the exact input hashes and the
ignored local plan. The first failed music-off control remains retained.
The separately authorized [TARGET.json](TARGET.json) records one later run:
all three original component/audio-evidence captures are valid, strict
controller/QEMU exits are 0, all 28 inputs are unchanged and the normalized
launch equals the original. The 74.515-second observation does not reproduce
the SPI assertion. There is no post-fatal snapshot or ownership witness.
The original failure and its unresolved cause remain open.

The game and returned-menu reported work peaks are 51,581 and 35,465 us;
their 28-ms/LCD deadline gates fail. The core 60-percent gate fails in all
three windows. No normal realtime or continuous-output acceptance follows.
The exact owned process IDs and their direct children are absent after terminal;
the host window was released immediately. No second run follows this result.

`tools/observe_spi_frame.py` wraps only the original helper's assertion and QMP
constructor. A healthy run adds no QMP command. The first original fatal error
invokes the existing strict game-profile observer through that same connection,
then rethrows the original exception even if capture fails. The adapter restores
the original functions and socket timeout. It reads the actual controller's
`uart-private.log` for reset qualification. State after reset/new boot is invalid
for fault ownership; absent a reset marker it remains unproven, never evidence of
the preceding instruction interleaving.

`tools/run_spi_frame_plan.py` checks 28 pinned inputs, admits one fresh output,
and runs only the music-off/returned-menu sequence with the original
`shift=3,align=off,sleep=on` setting. It reserves the final five seconds of the
300-second outer limit for owned-tree cleanup. It checks input hashes again and
compares the launch while normalizing only the case-local UART path and QMP
address. A zero QEMU shutdown code never waives the original firmware error or
the component/audio-evidence predicates. No automatic repeat follows.

Ten pure tests verify the wrapper boundaries, first-fatal behavior, timeout
restoration and unchanged success criteria. They open no QMP socket, application
process, compiler or device. The exact game ELF admits the existing observer's
strict layout; no guest-private-state reads are added before a fatal predicate.

The local command, after an explicit host handoff, is:

```powershell
& '<pinned IDF Python>' -B tools/run_spi_frame_plan.py --plan .build/spi-music-off-source-01/plan.json --execute
```

Without `--execute` this performs only input preflight. Raw UART, memory/task
snapshots and generated plans remain ignored and local. This diagnostic is not
whole-game, calibrated hardware timing, normal realtime playback, acoustic or
28-ms acceptance. No default, installed binary, board, SDK or model is changed.
