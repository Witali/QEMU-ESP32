# ESP8266 integration preparation

The human paused further ESP8266 diagnosis on 28 December 2026 after the
published integration/policy stage. The docs-only checkpoint at `1153151c51`
retains confirmed source facts and untested delay hypotheses. The proposed
sleep comparison is withdrawn and never run. No new experiment or correction
is admitted without explicit human resumption; see
[the pause/resume note](ESP8266_DELAY_DIAGNOSIS.md).

The ESP8266 owner relays the human's instruction to integrate the model into
main and push after testing. Primary main implementation is unchanged. The
first unpublished import was retained locally after its ancestry review found
private physical-run fingerprints in documentation. The clean integration
branch returned to its pinned main base and now has the sanitized single-parent
projection `2ed030225d880f0ab5f786474ce50ce027170920`, retained with qualification
tip `6aaf495f0de9ef9e877892a1e983abb144b291a3`. Main has merged that tested
source at `c1ec30311d34acf81bbbbb07c59931d0c9dc3fdc`. Normal main-only push is
independently server-verified at `f9ff025b2f`; installed runtimes are not replaced.

The later human-authorized ESP8266-only policy at `70d28931af` accepts plus/minus
10% for this delay observation. Main independently checks eight pure boundaries
and reassesses the immutable captured markers/UART: all eleven intervals meet
that policy, while the retained 3% reference fails and normal reset/full Hello
remain unaccepted. No new guest, emulator build, shared clock or other-chip
tolerance changes. The focused policy merge/documentation follows the first
publication and receives its own exact outgoing audit before normal main push.

## Exact sources and checkout

Integration branch `codex/esp8266-integration` starts at clean main
`01e54b88f8f4c03fdb582cc9e496a9d50be49112` in ordinary same-volume worktree
`.worktree/esp8266-integration`. The committed effective root ignore was
verified before its creation. Main owns the catalog, independent review and
final merge/publication workflow; the chip author owns adaptation and exact
test-capsule preparation in that checkout. No other integration checkout is
needed.

The first qualified input is `d3c7c03f31e90e764a37a8db614bfa59139c661f`, whose
implementation is `bdc47132ca`. Its owner reports 51 C tests, 252 SPI transfers,
17 controller cases and an actual NMI/W1C/RFI3 fixture positive. The unchanged
SDK reaches one Hello World; countdown timing and application restart remain
negative. Experimental RTC/I2C policies and strict defaults remain explicit.
This is not complete silicon, RF, timing, NVS or yoRadio qualification.

The selected source input is now explicitly
`80403e46796f4c331092dec2934a4bf1e3cc2bdd`: the
default-off UART timestamp implementation and test-only CRLF correction have
owner-collected 52 C tests, 252 SPI transfers, 17 cases and NMI/RFI3 positive.
Main reviewed the private UART/header/qtest delta: accepted-newline virtual
timestamps do not change shared clocks or tolerances. This qualifies source
selection, not the current-main integration candidate. The first CRLF test
negative remains retained.

The first local merge ancestry is preserved on
`codex/esp8266-integration-private-history`, without another worktree. That
retained branch is local only and must not be pushed or merged into the
publishable path. Before moving the integration branch, main verified its
exact expected commit, clean index/worktree and the new preservation ref;
the transition returned it to `01e54b88f8` without changing the topic or ignored
evidence. The chip author resumes the source/index with an exact-tree/squash
projection of the selected code and sanitized physical summaries. Deleting
the private fields in a descendant would not remove the imported ancestry.
The final outgoing-history audit remains mandatory for the projected result.

Main independently checks the 221 projected paths: selected implementation,
header, qtest and common ROM/provenance/license bytes match the qualified
source. Existing-file modifications are the declared conditional build wiring,
Git attributes and BIOS documentation. The complete existing CPU target, DMA
and RISC-V trees remain byte-identical to the pinned base. The three physical
summary documents contain no private run/device fingerprint fields or
operational ports/paths. This is source/path/sanitization evidence, not a fresh
integration compile, compatibility regression or publication approval.

Physical capture at the correct 74880 baud observes two greetings, full
countdown and restart, with eleven UART gaps near one second. The earlier
115200-baud capture negative is a harness configuration error; these physical
observations do not relabel emulator timing/reset failures. Physical backups,
identifiers, raw captures and private backup fingerprints remain outside
tracked/publication inputs. The actual quiet capture has closed and its owner
reports no remaining actors.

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

The first build proposal was withheld before launch: inherited Windows Git
configuration converted archived text to CRLF instead of the intended exact
LF export. No shell/compiler failure or integration result is inferred. Its
archive, inputs and empty outputs remain unchanged. A fresh proposal uses only
process-local Git EOL settings; no global configuration or source is modified.
The exact archive-to-Git and extraction checks also bind all seven source link
entries. On this host extraction produces ordinary file/directory copies, so
the reviewer checks their actual in-source target content and complete
materialized namespaces before/after, rather than assuming Windows reparse
links exist. The old proposal is not silently repaired or reused.

The replacement passes independent preflight: 12,075 local and 19,738 external
inputs, all 11,491 raw Git/archive identities, exact extraction, seven
materialized namespaces, two pure namespace-drift controls and 485 separately
bound canonical dependencies. It has one reviewed offline configure and one
Ninja graph with four jobs, six explicit current-source targets, a finite
3,600-second worker in an assigned private Job and no guest/SDK/device/runtime
operation. Its sole launcher consumes the new proposal once. Main now
independently collects all 31,813 inputs, namespace guards, six actual AMD64
products and the generated new/existing model configurations positive. Worker
and owner terminate zero in about 582 seconds, without compiler warning lines,
timeout or cleanup, and final Job processes are zero. Installed files, both
retained runtime snapshots and consumer pins are independently unchanged.

One separately frozen product-bound functional family passes independent
preflight: 40 copied inputs, 1,977 external authorities, fourteen serial
controllers and a 600-second private owner. It uses one of the shared four
guest slots, quiet process-local backends and no compiler/device access. The
graph covers 52 ESP8266 C tests, the 252-transfer SPI matrix, seventeen
startup/controller cases and NMI, plus existing ESP32/C3/S3 qtest, MMIO,
UART/clock/reset and guest-written dual-vCPU remaps. Main independently
collects all fourteen real zero child terminals and unchanged inputs positive:
TAP populations 52/14/22/1/16 have no skips; MMIO has 274 checks, C3 has twelve
read cases with 476 checks plus five invalid-input cases and two reset phases,
and S3 has 64 guest-written remaps on two vCPU threads. Natural Job0 and all
declared closure/input guards pass.

The separate unchanged stock-SDK witness is independently collected negative:
one greeting and complete 10..0 countdown, but all eleven delay brackets fail
the original one-second plus/minus 30 ms criterion; observed bounds are
1,038,521..1,097,151 microseconds. Normal application reset is unconfirmed,
with first invalid DPORT read `0x3ff00018` at `0x401049e9`. Controller/owner
return one honestly; guest QMP quit/exit0/EOF and Job0 pass without timeout or
cleanup, and only the disposable NVS sector changes. The human explicitly
retains the timing mismatch as technical debt for later correction. The tested
limited model may be integrated/published; full Hello World and yoRadio remain
open. No unchanged witness rerun, tolerance relaxation or runtime promotion is
needed for that source-integration decision.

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
