# Bluetooth device-profile qualification result

The requested candidate build and Bluetooth/ESP32/ESP32-C3/ESP32-S3 functional
regressions passed. All required outcomes are collected; there is no unresolved
functional negative. The installed QEMU and consumer-pinned runtimes are unchanged.

## Exact candidate

Implementation and controllers are frozen at
`642099902c74e8847261b297934a675ce8bb3615`, based on previously qualified
`ffa22d8a24c6980471614dc76431cd8cf0d0e7a9`, in branch
`codex/bluetooth-device-profiles`. Documentation-only checkpoint
`7318b83a05835b957fbdfcceb141861ba800fd73` has identical implementation bytes.
The candidate products remain under
`.worktree/bluetooth-device-profiles/.build/profiles-build01/src/build/`.

| Product | SHA256 |
| --- | --- |
| `qemu-system-xtensa.exe` | `130907de7a3f80a42baf6db2273085b3f104f5d169a821268652de59d105f14a` |
| `qemu-system-riscv32.exe` | `451bb2ae987afa6abc48ddf0ee6f2f102fa614f9839599e73a989b7d9321a52b` |
| ESP qtest driver | `38cbbdf97337b024fc3fd0a3d0ffd98a5082fe0bc25ce13d1a5fd4c200bcaf29` |
| Keyboard unit test | `b6e2b8a84c79e03e5d7f14d6cc6ff05e9dddcfe3ae2ac77cdda67df68813348f` |
| Profile unit test | `435f35bcde835840b6e2d15eba63120a9493033084c87d7d08b3e5b6d7e73cc3` |

One offline two-target Windows build compiled and linked all five products,
with at most four Ninja jobs and a 3600-second bound. Its owner collected
exit zero, no timeout, all 15,107 input pins unchanged and natural final Job zero.
Main independently rehashed all five products and compared archived code with
the exact Git source, retaining both archive and Git byte hashes and their
CRLF/LF-normalized text equality.

## Collected tests

| Selection | Actual result |
| --- | --- |
| Strict standalone C11 ordinary and NDEBUG | Keyboard 18 groups / 14,401 guards and profiles 15 groups / 5,545 guards in each mode; PASS |
| QEMU-linked unit tests | Both complete keyboard/profile suites; PASS |
| Unchanged keyboard UART2/QMP | 90 packets, 23 admitted reports, default CLI and old QMP `data:{}` compatibility; PASS |
| Classic Boot mouse UART2/QMP | 36 packets, Report ID2 and three USB bytes, Boot order and held-button/relative-motion semantics; PASS |
| Public BLE sensor UART2/QMP | 29 packets, default scan and ignored disable filter, Battery/Temperature/CCCD/error behavior; PASS |
| Public BLE data UART2/QMP | 55 packets, custom GATT discovery/read/write/notify, 26 admitted queued notifications and backpressure; PASS |
| Smoke02 | All 46 version/inventory/model/ISA/reset invocations, including ESP32/C3/S3 IRQ/UART/timers/DMA/memory, classic CPENABLE, C3 mstatus and ISA/reset with/without icount; PASS |
| Core01 | All 9 clock/UART/default-off-on/tail/ASCII/IDF6/SPI-delay0/25/SD/modular controllers; PASS |
| IO02 + IO03 | All 10 required I2S/DAC/timeline/LCD/PCF8574/75/services/network/slirp controllers; positive outcomes retained without repeating completed groups |

There are 69 functional invocations across the final selection, including
linked unit tests and version/inventory checks. Each executed owner retained
unchanged input pins and actual terminal/child collection with final Job zero.
Host audio was disabled; functional guests used independent outputs/sockets.
No host-speed or physical timing conclusion is drawn.

The [aggregate record](validation/bt-device-profiles-qualification-20261227.json)
binds every source/product, manifest, owner, command plan, receipt and report.
The [native proof record](validation/bt-device-profiles-native-20261227.json)
retains the original four expected scan failures and all-positive confirmation.
Raw logs, launchers, generated images and binaries remain in ignored capsules.

## Official-contract fixes and first negatives

Read-only review against [Core 6.0 HCI](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host-controller-interface/host-controller-interface-functional-specification.html)
7.8.10/11 found two actual scan mismatches: reset defaults were not usable,
and the duplicate-filter field was incorrectly validated while disabling.
Independent old-source controls reproduced both failures in both strict modes;
the two focused corrections passed the complete native suites and actual UART2.
The [ATT](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host/attribute-protocol--att-.html),
[GATT](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host/generic-attribute-profile--gatt-.html)
and [HID 1.1.2](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/hid_v1-1-2_1761240898/HID_v1.1.2/out/en/index-en.html)
contracts and this tree's typed chardev/QAPI source bound the remaining review.

Smoke01 stopped before model tests when restricted Windows execution denied
AF_UNIX bind with WSA10013. Independent short/long and native/forward-slash
controls all failed inside that restriction and all passed outside it. Fresh
Smoke02 passed the unchanged complete matrix with normal reviewed host-socket
execution. No emulator or test assertion was changed for this launcher negative.

IO01 was never launched: review caught stale slirp output/report paths and
fresh IO02 corrected both. IO02 completed four audio controllers and all 16 LCD
outcomes before an erroneous runner declaration demanded a nonexistent panel
JSON file. The frozen panel helper reports via stdout and exit status; its exact
four rejection plus twelve mode/rotation PASS lines, zero exit, empty stderr and
natural collection were independently checked. Those five positives remain
valid. Fresh IO03 completed only the five previously unexecuted controllers.
Both genuine PCF JSON report contracts remain strict. No old evidence was edited.

## Preservation and qualification boundary

Existing hardware, CPU, clock, reset, IRQ and UART implementations are unchanged.
The source changes are isolated diagnostic profiles plus their shared chardev,
typed QAPI/Meson registration and tests. All 28 installed `bin`/`share` hashes
match the pre-task baseline. Both previous-runtime snapshots (20 files total),
FIFO binary `b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf`
and clean C3 worktree `6d8606eb86593b066d418c6c4cede317ca0722d0` are preserved.
All eight prior keyboard qualification capsule receipts and report hashes were
also independently verified unchanged.

This qualifies optional deterministic fixtures: default Classic keyboard,
Classic Boot mouse, public unencrypted BLE sensor and GATT data exchange.
Firmware adapters, official SDK examples, real pairing/radio/cryptographic
interoperability, SDP, BLE HIDS/SMP and audio profiles remain outside this result.
The implementation remains in its isolated branch and task-local candidate;
main records the reviewed evidence under the human's build/test instruction.
