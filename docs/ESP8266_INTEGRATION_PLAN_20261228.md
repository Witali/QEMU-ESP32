# ESP8266 integration preparation

The ESP8266 owner relays the human's instruction to integrate the model into
main and push after testing. This plan records source-only preparation. No
implementation has been imported, no integration compiler/guest has run and
no publication or installed-runtime replacement follows from this document.

## Exact sources and checkout

Integration branch `codex/esp8266-integration` starts at clean main
`01e54b88f8f4c03fdb582cc9e496a9d50be49112` in ordinary same-volume worktree
`.worktree/esp8266-integration`. The committed effective root ignore was
verified before its creation. Main owns the catalog, independent review and
final merge/publication workflow; the chip author owns adaptation and exact
test-capsule preparation in that checkout. No other integration checkout is
needed.

Use qualified evidence tip `d3c7c03f31e90e764a37a8db614bfa59139c661f`, whose
implementation is `bdc47132ca`. Its owner reports 51 C tests, 252 SPI transfers,
17 controller cases and an actual NMI/W1C/RFI3 fixture positive. The unchanged
SDK reaches one Hello World; countdown timing and application restart remain
negative. Experimental RTC/I2C policies and strict defaults remain explicit.
This is not complete silicon, RF, timing, NVS or yoRadio qualification.

Optional sanitized physical-ROM identity documentation at
`82227934445200e4f7ef385d4fec11e317018d85` needs its own exact-file review.
Uncompiled default-off UART timestamp source `4924611f72` is excluded until
separate actual qualification. Physical backups, identifiers and raw captures
remain outside tracked/publication inputs.

## Source and contract review

The initial topic/base diff contains private ESP8266 board/peripheral sources,
headers, tests, tools, ROM/provenance and documentation. Shared build changes
are conditional Meson/Kconfig/qtest wiring and file-specific Git attributes.
This first path review does not prove compatibility with current main.

Main has changed common NOR, UART, GDMA and other ESP infrastructure since the
topic's older base. Inspect the exact APIs consumed by the new private board,
SSI/NOR, chardev and reset/IRQ/clock paths before importing/adapting code.
Prefer chip-local adaptation. Any shared semantic change requires an explicit
contract review and regressions for every affected existing workflow. Do not
infer equivalence from peripheral names.

Preserve existing machine defaults, reset/clock/IRQ behavior, interfaces and
supported targets. The new configuration's availability and optional feature
defaults must be demonstrated from the actual generated build configuration.
Migration/experimental limitations and all retained negatives stay documented.

Inspect source, data and history before choosing a full topic merge versus an
exact-file projection. Importing a model does not imply importing private run
records or unrelated research history. Preserve source licenses and required
ROM provenance; never substitute a physical backup for the retained mask ROM.

## Required fresh tests

Freeze the exact integrated source, selected configuration, tool/dependency
closure and fresh outputs before any workload admission. No old build/cache or
consumed release is reused. Use finite owned processes, actual started/terminal
metadata, unchanged-input guards and truthful negative collection.

The integration candidate must build its relevant system/qtest targets and run
meaningful ESP8266 component, boot/reset/IRQ, SPI/flash/cache, UART, RTC/WDT and
WDEV/NMI controls for its declared features. Repeat the actual stock-SDK startup
witness on isolated writable copies with the correct configuration/console
contract. Keep timing/restart failures separate from a first-greeting positive.

Required existing-model regressions include ESP32, ESP32-C3 and ESP32-S3.
Select tests against current main's actual capabilities, with paired source/
configuration evidence where shared behavior could change. The unmerged BLE
HIDS provider is a separate qualified candidate, not an assumed feature of
main's integration build. Expand coverage when the exact shared change scope
requires it.

The shared four-guest ceiling counts actual guests across chats, including
qtest. Compiler/native-host cases have separate headroom/ownership assessment.
The already admitted BLE functional measurement and strict host comparison
retain their own source/outputs/owners; do not duplicate their launchers or
start new work during an explicitly sensitive physical capture.

## Final main and publication gates

After actual positive integration-source collection, independently review the
final source scope and limitations. Preserve installed QEMU, rollback images
and consumer-pinned runtimes; source merge/publication does not authorize their
replacement.

Before a normal authorized main push, inspect the exact outgoing content and
all history/refs newly exposed, including documentation, generated artifacts,
ROM data, metadata and earlier commits. Local attribution follows the standing
Git identity exception. If personal data/secrets or intended disclosure are
uncertain, stop that external action and redact/exclude or obtain the required
two separate confirmations for the exact data and destination. Internal-chat
coordination consent is not external-publication consent.

Publish only the intended main ref after tests and the outgoing audit. No force,
unrelated refs/tags, runtime installation or physical action is implied.
