# Full-game BLE QEMU validation

The external-HCI full-game SDK build passes. The first full-game input case is
**negative** after a positive secure-menu and engine-loading prefix. Game input
and gameplay are not accepted from that prefix.

## Frozen scope

The qualified QEMU provider remains implementation
`5bbe63e7b576296ce420e7f15223beaab8ed19fb`, retained by the closed baseline
documentation tip `99433f487f51acf94c5b86b36ad443d5ba2760e5`.
Firmware source is `46d29306db6e813d2f7faadc73a61279c5829666`, runtime
`9d9fbbd4edb6d8e10b1c56a99030b1828df0273a`; the isolated diagnostic projection
is `f443d5f1a106d602aae744763de0e87e4705f7e2`. The first test uses source
`a1b0494c107548d17aeab1fdec95b9bf30bf15da`.

This is a separately named `CONFIG_PM_QEMU=n` project with genuine
controller-disabled NimBLE/UART2, Persistent/Compatible admission and a public
synthetic restored-store fixture. Production controller/security defaults are
unchanged. The selected full sound, ready605/SP63 data, M32 metadata reuse,
native ST7789, DAC and FatFS/SDSPI paths remain active. Flash menu copies,
FieldBuffer, touch, PSRAM and legacy QEMU audit/ASCII input operands are absent.

The [source plan](BT_BLE_FULL_GAME_SOURCE_PLAN_20261228.md) records the exact
resource/SD contracts. Ordinary ROM boots a merged 4 MiB image with initially
blank NVS. The 32 MiB FAT seed contains the current byte-exact 142-resource cold
pack; each guest uses disposable Flash/SD copies. Two CPUs and virtual DAC
22050 Hz/volume100 are explicit, with host audio disabled.

## SDK collection

SDK03 completed the 1119-step graph and all configuration, source-operand,
host/store/decoder, symbol and partition checks. Main independently rehashed
all 51,397 immutable inputs, the complete 31,837-file SDK inventory and eight
products after collection. The one combined SDK child and its owner returned zero, without timeout
or forced cleanup; the private Job naturally reached zero processes.

| Actual artifact/accounting | Result |
| --- | --- |
| Diagnostic application | 3,920,864 bytes; eight product sizes/hashes independently verified in retained local evidence |
| ELF | Actual 32-bit little-endian Xtensa image |
| Factory partition | Offset `0x10000`, capacity `0x3f0000`; 207,904 bytes spare |
| Allocated ELF DRAM / IRAM sections | 99,196 / 62,604 bytes |
| Actual static audio / Bluetooth owner stack symbols | 6,016 / 4,096 bytes |
| Effective main-task stack | 6,144 bytes, preserving the real worker defaults |

The topic SDK evidence checkpoint is
`db0a62230fdff4ebc5f238a4ef2a525c2d4edda9`. The owner's separate
internal-controller UI hardware application is 4,093,840 bytes; it is a
different build scope. Its nine semantic child terminals are not a child-count
claim for this one-child diagnostic producer. Private execution/product/owner
fingerprints and operational paths are excluded from this summary.

SDK01 was never launched. SDK02 stopped after reconfiguration at a wrong test
expectation of an 8192-byte main stack; application compilation was not reached.
Its retained tree also exposed a CMakeCache parser that admitted newlines in
keys. SDK03 changes only those two verifier errors and fresh capsule paths;
the firmware recipe was preserved. Both results remain distinct.

## First ordinary-ROM guest

Guest01 used one fresh-store case. Official offline image merging matched the
independently assembled layout. The following stages were observed:

- A complete one-peer generic `PMBT LIST/DEVICE/END` generation and real
  `SELECT 1` / `CONNECT 1` owner acknowledgements.
- Actual SDK security metadata: status0, lookup0, encrypted1, authenticated1,
  bonded1, key size16 and Compatible1.
- Native LCD snapshots, storage/audio initialization and the actual
  `PMBT GAME_HANDOFF` receipt. The first engine observation had movie1,
  ticks0, seven input-merge polls and no input edges.

Only the first Enter notification was injected. The next engine query reached
its observation deadline at the frozen helper's line104; its process-exit
predicate is line103. No Enter receipt, engine transition or Right stage was
accepted. Final model counters show one report, no model fault and a cleared
link; the safe firmware log records disconnect reason531. Those facts do not
identify the original engine failure or establish an emulator defect.

The verified monitor subsequently accepted the controller's QMP quit. QEMU
then returned zero with real pipe EOF and a joined reader, without forced
cleanup. This is controlled collection after a negative observation, not proof
of spontaneous QEMU termination or a successful game test.

The outer owner returned one without hitting its own timeout, naturally
collected its Job to zero and verified all 66,548 inputs unchanged. Main
independently repeated that complete input check, SDK inventory/worker outcome
review and snapshot hash checks.

## Next discriminator and protection

The unchanged engine can return false from movie decoding or from real
`inits_game` resource/allocation paths. A normal intro key completion itself
returns true. Existing error logging already carries source file/line/function
identity, but the first strict console filter dropped that identity together
with variable log bodies. An observation-only follow-up is conditionally
authorized after exact source/privacy/ownership review: preserve only bounded
source identity and the fixed engine-stopped marker, without format arguments,
paths, panic dumps or another firmware/model change. No follow-up result is
claimed here.

After this collection, all 28 installed QEMU files, both complete ten-file
rollback snapshots, FIFO binary and clean pinned C3 consumer still match the
protected baseline. No runtime installation, implementation merge, push or
physical action occurred. The earlier 71 accepted provider regression
selections and nine minimal-host restored-store cases remain their original
separate qualifications. First pairing/SMP, RF/cipher compatibility, physical
latency, full-game reset/reconnect and gameplay remain unproved.
