# Windows device DLL current-tree checkpoint

This checkpoint closes the finite current-tree family at its first failure.
The native configure step passed, but the early I2C unit-test link failed.
The family remains failed. It provides no current-tree device runtime or
independent-rebuild acceptance.

## Source and intended checks

The tested source was `6e01c915cc8ac32210b346ab91a049bf75ced094` on
`codex/windows-device-dll`, including the merged Wi-Fi, RGB and GDMA fixes.
The build used the actual Windows checkout, verified LF shell entry points,
the pinned MinGW/Python environment and shared dependencies. No installed
runtime was replaced.

The finite sequence selected Xtensa and RISC-V hosts, PCF and SSD1306 providers,
real I2C/PCF/mux and existing RGB/GDMA unit tests, ESP32/C3 address and OLED
controls, existing Xtensa/S3 peripheral regressions, and two controlled
implementation-only DLL rebuilds. These were intended checks; the sequence
stopped before unit execution.

## Actual outcome

| Stage | Observed result |
| --- | --- |
| Offline configure | Exit 0 |
| Selected output dependency checks | Passed for the configured edges; shared GLib, Pixman and Slirp selected where used |
| Fixed-host graph inspection | Passed: provider objects/archives excluded from the inspected host and symbol-generator dependency boundary |
| Early four-target unit build | Exit 1 at the I2C address unit link |
| Unit execution | Not reached |
| Main EXE and device DLL build | Not reached |
| Device traffic, pixels and affected-machine regressions | Not reached |
| Controlled edits and DLL-only rebuilds | Not reached; no source variant applied |

The production I2C core, PCF8574/PCF8575 models and new unit source compiled.
Linking `test-i2c-address.exe` then reported unresolved
`qdev_init_gpio_in`, `qdev_init_gpio_out` and `qdev_init_gpio_out_named`.
The test target included `hwcore`, whose sources omit `hw/core/gpio.c`;
that implementation normally belongs to the system sourceset. The standalone
test target had not included it explicitly. This is a test-target dependency
defect, not a passing or failing runtime result for the device models.

The configured dependency boundary is source/build-graph evidence only.
It does not replace an actual module compile/link ledger, unchanged EXE and
symbol bytes/mtimes, or fresh-process traffic through the changed DLL.

## Closure and retained evidence

Both direct children closed naturally with terminals `[0, 1]`. All four
capture streams reached EOF and both pairs of reader threads closed. There
was no timeout or forced cleanup, and the final Job active count was zero.
Complete input checks passed before and after; independent collection
rehashed 50,292 pinned files and confirmed source restoration. The original
report and all streams remain unchanged in ignored local storage.

| Evidence identity | SHA-256 |
| --- | --- |
| Frozen current-tree plan | `8061ba15dbb2d8777d1fbf26283d9a47ff107d2caacdf767cfef6f587486f9f0` |
| Original failed report | `7868480974eebf4a55569d3a3f2d432e4a4fd64bdc728afe0f69a72e247dccd1` |
| Independent negative collection | `968cb9a2a7ef4a470b145fd48a01f1a944d5dca767ff43bbb4b1492a35f127d9` |

The complete family took 391.53 seconds, including input and closure
collection. This is not a DLL performance or build-turnaround comparison.
Raw commands, logs, binaries, environment and machine metadata stay local.

## Focused correction and remaining gates

Commit `e9bdc8251e667a9ef1ef6cb6391ba5f295a5d198` adds the existing
`hw/core/gpio.c` implementation only to the I2C address unit's source list.
It changes no production source, default selection or device callback.
The one-line diff and whitespace check passed. No native retry was run, so
the corrected test link and its runtime cases remain unverified.

The [retained PCF pair](windows-device-dll-pcf.md) still provides its earlier
same-import-set DLL-only rebuild and fresh-load proof. It is a different
source/configuration pair and does not qualify this newer tree.

Before integration, the current tree still needs the corrected unit build
and execution; current PCF/SSD DLL and import checks; address straps, ranges,
collisions and lifecycle tests; actual ESP32/C3/S3 and RGB/GDMA regressions;
and the two implementation-only rebuild ledgers. Default-off compatibility,
complete wrapper cleanup/reparent coverage and a matched built-in/DLL runtime
comparison also remain open. No runtime slowdown percentage is established.
The profile compiler's omitted-address behavior and later GPIO/SPI routing
work remain separate scopes in the implementation plan.

Work is paused after this finite checkpoint. Publishing the source checkpoint
does not promote it to a qualified or installed runtime.
