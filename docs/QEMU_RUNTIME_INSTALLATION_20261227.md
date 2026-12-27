# Installed QEMU promotion, 27 December 2026

The human explicitly requested promoting the tested main implementation into
the repository-local Windows installation, preserving the previous binaries
and rollback, then publishing main. Installation is complete. The separate
[migration result](UPSTREAM_MIGRATION_RESULT_20261227.md) remains the earlier
source-integration checkpoint and its original runtime hashes are historical.

## Installed identities

The source at deployment is `326e3a523457abff9f632a70a656f72f11585606` on main.
Its emulator implementation matches the qualified candidate exactly. No new
compiler run was needed. The qualified executables are copied without editing:

| Installed file | SHA-256 | Actual build source |
| --- | --- | --- |
| `bin/qemu-system-xtensa.exe` | `046c15751633d1336e8d7599d22566bfbd09562f061d0753abbae58c0d183bd1` | `97fd0505fa481ebbabfcee2df3d2b3e6069ffd8c` |
| `bin/qemu-system-xtensa-sdspi.exe` | Same Xtensa hash; compatibility alias | Same Xtensa source |
| `bin/qemu-system-riscv32.exe` | `c73fae968fb452c78a55fddd2057f675fb458123167d0310b87120037c4e3f8d` | `3ad918615282ad20f1999690a5227b636e990fe4` |

The displayed package version remains `esp-upstream-97fd0505fa`, including
the later corrected RISC-V relink. Exact hashes and build sources identify
the binaries. ESP debug logging is disabled, matching the qualified build.
`bin/.qemu-runtime.json` and existing installer markers record these identities.
Installer markers describe the deployment source; subsequent documentation
commits do not alter the installed binary or its actual build-source identity.

The ten existing local ROM fixtures were copied with hash verification into
`share/qemu` and the tested `bin/qemu-bundle/qemu/share` layout. The latter
matches Windows relocation in `util/cutils.c:get_relocated_path()`. No ROM was
downloaded. C2 still needs its separate user/local `esp32c2-rev200-rom.bin`;
machine inventory does not supply that asset.

## Backup and rollback

The complete previous `bin` and `share` trees, including all installer markers,
are retained at `.build/runtime-upgrade-20261227/previous`. Its snapshot binds
all ten old files. A second identical snapshot is retained in `previous02`.
The previous executable identities are:

| Old executable | SHA-256 |
| --- | --- |
| Xtensa and SDSPI alias | `2d9df6b4d9b9717da0ecfb416bcff2d5ec0ac61692083df336f0f15a8dd21ecd` |
| RISC-V32 | `a74f3324430b306618aa88a52649dbb93c32eac6d0b87926d335754346abbf0b` |

Close any installed QEMU process, then run this from the repository root:

```powershell
& .\.build\runtime-upgrade-20261227\previous\rollback.ps1
```

The wrapper uses the existing local MinGW Python and `tools/qemu_runtime.py`.
Restore verifies every backup hash and checks that installed files still match
the deployment receipt. If files were later changed or added, it refuses to
overwrite them. Successful rollback restores both trees, and retains the
displaced new installation in a fresh transaction directory. No backup tree
is deleted. Keep the local `.build/runtime-upgrade-20261227` folder.

Six unit controls cover exact restoration, interrupted second-directory
activation, corrupt backups, later user additions, escaped state paths and a
receipt-write failure. A rehearsal used the actual old/new file sets. The
first real activation was also rolled back to every original hash before the
final activation, so rollback is verified on the installed root itself.

## Installed-path acceptance and retained diagnostics

Eleven required checks pass across the retained finite batches: all three
executable versions; Xtensa/RISC-V machine and SDL inventories; ESP32, S3,
C3 and the SDSPI alias initializing paused, finding ROMs without `-L`,
returning `running=false`, and exiting naturally through QMP. No guest
instructions, physical devices, host audio or external network were used.
All private Windows Jobs ended empty, without timeout or changed input pins.

The initial batched stdio QMP control returned JSON parser errors on both old
and new executables; this remains a transport diagnostic rather than evidence
of a new source regression. Required starts use a localhost socket and
sequential greeting/capability/status/quit exchange as specified in
`docs/interop/qmp-spec.rst`. Two launch-setting negatives are also preserved:
the relocated old control needed its explicit backup ROM directory, and C3
needed `-M esp32c3,audiodev=installation` to bind its explicit `none` backend.
The C3 binding follows `hw/riscv/esp32c3.c` and the machine audiodev property.
Successful earlier checks were retained; the final batch ran only the two
unfinished cases. No emulator changes were made to satisfy these probes.

The canonical [installation receipt](validation/runtime-installation-20261227.json)
records all file hashes, exact commands, retained negatives and owner/log
identities. Original candidate capsules and evidence remain unchanged.

Consumer-qualified FIFO binary `b9ef6d5f...` and C3 source `6d8606eb8659...`
were rechecked unchanged. Their worktrees and PowerManga contracts are not
promoted by this root installation. ESP8266 and Bluetooth model work remain
separate branches. Runtime files, backups and candidates are ignored and are
excluded from the user-authorized source-only main publication.
