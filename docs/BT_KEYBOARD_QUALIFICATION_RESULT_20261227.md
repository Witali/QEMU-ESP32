# Bluetooth keyboard qualification result

The optional synthetic Classic H4/Boot keyboard and the required existing-model
regressions passed. This qualifies the QEMU test backend, not an ESP-IDF
controller library, firmware adapter, physical keyboard, radio or encryption.
The installed QEMU and consumer-pinned runtimes are unchanged.

## Exact source and products

* Published starting main: `632760d825abbe87c54f1a4b1d2d07c564d74341`.
* Built model, QAPI registration and C unit source:
  `dca1950a3c41273d4898053a7a6db858280b9db0`.
* Qualified topic: `314d9f450cca44c8fd492b68608f036f23546c6c`.
  Its seven model/registration/C-test files are identical to the built source.
  Later changes are documentation and Python test corrections. The backend
  controller is from `7cca0d73194000d42224c50c9fc8a05a26ca1c85`;
  the corrected existing UART oracle is from the qualified topic tip.
* Both Windows executables, the ESP qtest driver and the QEMU-linked unit
  test were built offline in one collected four-job, 3600-second bounded case.

| Product | SHA256 |
| --- | --- |
| Xtensa | `c81b2b22f4aab298b3e0b6c1d0dd5516b0a4c7c8ae00c0bf9ef40f75eeded49e` |
| RISC-V | `58d80edfcd4729c94e55418e7f4d3cae35d625344a72f8d0dfecef50f54c2b7b` |
| ESP qtest driver | `e4dd2873dacc487fc0d64cec8e5daf6f2529e9b615eb0bdca18e84f959a2fc53` |
| QEMU-linked Bluetooth unit test | `6275eb7917de0a27ed282be697ec3f781bfbe7d3fa99190b5e72cf4c421e5b19` |

The [machine-readable record](validation/bt-keyboard-qualification-20261227.json)
binds source files, products, command-plan/manifest/owner/receipt/log digests,
individual outcomes and protected-runtime checks. Its ignored local capsules
are under `.build/bluetooth-qualification-20261227/`. Git-source and frozen
archive byte hashes are both retained; archive text equals source after
CRLF/LF normalization. No capsule or first negative was overwritten.

## Collected results

| Selection | Result |
| --- | --- |
| Standalone strict C11 ordinary and NDEBUG | 18 groups and 14,401 guards per mode; PASS |
| QEMU-linked Bluetooth unit test | All 18 groups; PASS |
| Actual classic UART2/QMP backend | 90 wire packets, 23 admitted reports; PASS |
| Both-architecture smoke matrix | 46 invocations including inventories/version checks, ESP32/C3/S3 C qtests, C3 mstatus, classic CPENABLE, S3 guest-written MTTCG remaps, CLIC and RISC-V ISA/reset with/without icount; PASS |
| Clock | Retained positive core02 clock controller; PASS |
| Existing UART, tail RX, ASCII keyboard | core03 positives; corrected default/off/on RX observations equal on retained prior and candidate binaries; PASS |
| IDF6 register compatibility, SPI input delay 0/25 ns, SD SPI, classic modular peripherals | All five core04 controllers; PASS |
| I2S reset, I2S/DAC timeline, DAC PCM/timeline, LCD, PCF8574/75, services, pure network helper and owned localhost slirp migration | All ten io01 controllers; PASS |

The backend test checks Boot acknowledgement before the interrupt channel,
Report ID1 plus USB8, current GET_REPORT without consuming queued reports,
modifiers/press/release, credits, bounded queues and atomic backpressure,
reset/disconnect/fault recovery, independent instances and UART0 isolation.
It checks default absence, QOM errors/lifetime, complete migration blocker
counts, actual system-reset counter advancement, and logging/replay rejection.
Guests were isolated functional tests with finite private Jobs; no host audio,
device access or elapsed-speed inference was used. Every executed owner
collected unchanged input pins and natural final active-process count zero.

## Official contracts and retained negatives

The [Core 6.0 HCI specification](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host-controller-interface/host-controller-interface-functional-specification.html)
7.3.39/40 controls ignored synchronous-buffer fields, Host Completed commands
without a connection and the valid zero-handle boundary. The
[L2CAP specification](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host/logical-link-control-and-adaptation-protocol-specification.html)
and [HID 1.1.2](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/hid_v1-1-2_1761240898/HID_v1.1.2/out/en/index-en.html)
3.1.2.2/3.1.2.3/3.3.1/3.3.2 determine unsupported HID_CONTROL handling,
instantaneous GET_REPORT, Boot ordering and Bluetooth report framing.
QEMU's version-bound chardev/QOM/reset/migration source is the API authority.

The [native record](validation/bt-keyboard-native-20261227.json) retains the
launcher, compiler and Echo-length fixture negatives. Ten declared old-source
semantic negatives matched before focused HCI/GET_REPORT/HID_CONTROL fixes;
the final two-mode suite is all positive. The partial-Boot-ACK disconnect
control passed on the old source, so no speculative Boot-state fix was made.
Unsupported virtual-cable operations remain explicitly unsupported and ignored.

Build01 stopped at an owner script-name guard before launch; fresh Build02
passed. Core02 exposed an old UART test assuming normalized FIFO occupancy
in UART_MEM_RX_STATUS. The retained pre-Bluetooth executable reproduced it.
[ESP32 TRM v5.9](https://documentation.espressif.com/esp32_technical_reference_manual_en.pdf),
register 19.25, defines separate read/write offsets. Only the test was corrected;
old and new executable observations then matched exactly. Core03's subsequent
IDF6 output-directory guard stopped before a VM; core04 used fresh direct
`.build` children and passed without weakening the guard.

There are no unresolved qualification negatives. Diagnostic authentication
and encryption events remain synthetic; the documented terminal Hardware
Error/Event Mask exception remains diagnostic. BLE/GATT, other HID classes,
audio profiles, SPP/RFCOMM and virtual-cable support are outside this result.

## Integration and preservation

No existing machine, CPU, UART, clock, reset or IRQ implementation changed.
Existing-file implementation changes are limited to opt-in chardev/QAPI/Meson
registration; the existing UART file change is a test-oracle correction.
The topic adds its isolated core, backend, header, unit/controller tests and docs.

All 28 installed `bin`/`share` hashes equal the pre-task baseline. Both complete
previous-runtime snapshots remain valid. The FIFO binary remains
`b9ef6d5f506590611669804305565d7db882c36d1107f225119b3affd62586cf`;
the clean C3 worktree remains at `6d8606eb86593b066d418c6c4cede317ca0722d0`.
The candidate products stay in ignored build outputs and are not installed.

The human authorized integrating this exact qualified topic and pushing main.
The main branch catalog records the resulting merge; the final publication
receipt independently binds local and server tips. Other branches/tags,
including the separate ESP8266 workstream, are not selected for publication.
