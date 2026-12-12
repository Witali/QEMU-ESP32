# Frozen 427b SPI assertion and QMP replay

The 12 December 2026 control preserves runtime source
`427b6fed08fed59d15cf565f9f50ec7aefc1604a`; the application owner froze its
original failure at `2cc2c44ea3e4b29c40c42bea6da8e1edd4db9e5f`. No QEMU model,
firmware, SDK, board or installed executable change is part of this diagnosis.
The normal playback/deadline goal remains separate from functional admission.

## Saved failure and source discrimination

The original full functional controller exited 1 after 49.25 host seconds.
It reports `spi_intr spi_master.c:1023 (host->cur_cs == DEV_NUM_MAX)` after the
paused tick-2089 checkpoint. Last field telemetry is submitted 248/completed 247,
active 1/errors 0. These are preceding records, not an atomic fault snapshot.
No diagnostic state was captured in that original case.

The exact new ELF is SHA256
`704defb2413c77a5d5c5d8941117facf4ce50e0ce8f3b7f221e06e68bc60aa86`;
Flash is `c66a3e9c91b90fd4712723b30b7909bc5e22e71a6f9072b70a6f42a65242510b`.
The app is 4,082,784 B with 45,984 B spare. Source comparison with 650679a
changes only `components/pm_resources/src/pm_lp4v.c` among runtime files: an
exact n=16 index permutation. Research-only additions are distinct. Exact PCM
and smaller modeled work do not establish SPI safety or normal playback.

The generated bus-lock source still hashes
`f440987daedea86d0bd59fc5faa0ab6a056fddec13f5f8f9dfc728dabe0c431a`,
contains upstream fix `a16c00376b85ffcf48b1ba53e96d83dd47f76fd5`, and appears
exactly once as the SPI source in the compile database. The shared SDK's
bus-lock/master/panel-IO files retain their previously recorded hashes.
This is the separate `cur_cs` assertion, not evidence that the null-reread
overlay disappeared. Four exact ELF routine bodies (`spi_intr`,
`spi_bus_lock_bg_exit`, `spi_device_polling_start`, `spi_device_polling_end`)
match the frozen `hybrid-frame-01`/650 control at equal addresses and sizes.
No whole-image identity or causal attribution follows from that equality.

The new ELF resolves the stack through `panic_abort`, `esp_system_abort`,
`__assert_func`, `spi_intr`, then interrupted main-task graphics:
`pm_deflate_decode`, `pm_storage_decode_mapped`, `frame_packet`, `restore`,
`sp63_restore_verified_mapped`, `pm_jpf_flash_frame`, `resource_load`,
`pm_engine_frame_ref`, `draw_sprite`, `spaceship_draw`, `update_frame`,
`engine_step`, `pm_engine_step_raster`, `app_main`, `main_task`.
This does not show a simultaneous main-task panel API call. LCD uses SPI2;
SD uses SPI3, but the failing host is not established by this stack.

The assertion alone does not prove that `spi_bus_lock_bg_entry` skipped
completion cleanup. Another core could change `cur_cs` after `spi_post_trans`
clears it and publishes a result. Also, post-fatal `in_isr=true` is not evidence
of its old value: entry writes that state. The early color callback alone is
insufficient proof of application misuse because IDF acquires/drains/waits in
its panel polling paths. Both ownership paths remain open pending observation.

## Smallest instrumented control

The original `run.py`, `original_engine_test.py` and `work_shutdown.py` hashes
match the December-10 tested controller. Exact launch remains two CPUs,
single TCG, fixed shift3/align=off/sleep=off, compatibility nativeSD40,
display none/audio none, unchanged b9 and SD. Model SHA256 is
`b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf`;
SD SHA256 is `53a067f10f2945d322c27f571037c2a66a16a309f238556f069af5f489147c2a`.

The existing same-QMP capture path from `fa1394f` admits the new ELF without
layout changes. Its field object is now 120 B, versus 112 B in the older pair;
the reader obtains offsets dynamically. Required host/lock/transfer/task fields
and 16-byte task names were checked through the static ELF reader only.

Host-only source checkpoint `b1911f5aec467ac34ae26024b42955e29569bdae` adds
reset-phase metadata and a bounded one-case supervisor. Reset announced/new
boot after the first fatal marker makes a captured ownership state **invalid**.
No reset marker makes it **unproven**, never an observation of the preceding
interleaving. Five pure text cases cover this classification. These checks
do not validate a live fault capture by themselves.

`tools/run_spi_capture_plan.py` defaults to hash verification only. Its explicit
`--execute` mode invokes `tools/observe_spi_curcs.py` with the exact case ELF,
original controller arguments and a fresh task-local ignored output. It retains
the 1,400-second outer ceiling, checks inputs before/after, and cleans its owned
process tree on termination. The original fatal exception is always rethrown;
no capture error or validity label changes a functional predicate.

The candidate plan has 16 pinned files and SHA256
`943859de13f6654a46c98f53b36928c47ab17536bf4ee8b39786ebd321f8b7ba`.
It is local at `.build/spi-427-source-20261212/candidate-plan.json`.
After the explicit host handoff, exactly one invocation was admitted:

```powershell
& '<IDF Python>' -B tools/run_spi_capture_plan.py --plan .build/spi-427-source-20261212/candidate-plan.json --execute
```

Fresh output is `.build/spi-427-capture-20261212-01/state`. A separate control 650
plan is prepared, but no baseline or repeat runs automatically. The original
failed image/logs remain in place. Raw logs, capture state, generated plans and
screenshots remain ignored/local; only sanitized findings and hashes belong in
the source receipt. A non-reproduction would not exonerate firmware or QEMU.

## Observed terminal and limits

The one admitted candidate replay passed all 40/40 original predicates, normal
QMP shutdown exit 0 and controller exit 0 after 269.093 host seconds. No outer
timeout occurred. All 16 pinned files were unchanged. It completed all 42 level
phases, 14 guardians, 17,152 progression updates/17,029 synthetic ticks and the
140-frame ending. An explicit terminal process check found neither owned
controller nor QEMU still running; the exclusive host slot was released.

No fatal predicate occurred, so no `spi-post-fatal.json` was created. There is
no new fault-ownership snapshot, reset-phase runtime witness or observed
preceding interleaving. This is bounded non-reproduction, not a correction,
universal safety claim, source/QEMU exoneration or normal-playback/28-ms/audio
acceptance. The first failing 427 control and all earlier `cur_cs`/null-fault
evidence remain distinct. No contemporaneous650 control or further repeat ran.
The elapsed host duration is descriptive, not a calibrated speed comparison.

The [sanitized source/result receipt](validation/spi-curcs-427-replay-20261212.json)
binds original failure artifacts, exact image/source/controller hashes,
routine-body comparison, observer preparation and all original predicates.
Raw diagnostic inputs and complete execution artifacts stay local/ignored.
