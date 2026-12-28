# Genuine NimBLE UART2 diagnostic guest

This separate ESP32 project exercises the immutable firmware input component
at `fdf1de5e394df60f8323868c817f115116d3748c`, the real ESP-IDF NimBLE host,
its standard store and HID discovery/decoder. `prepare.py` exports source into
a fresh task-owned build tree. The internal-controller startup block is
replaced by the SDK's genuine `nimble_port_init()` external-HCI path, and its
unused `esp_bt.h` include is excluded because the disabled-controller SDK
does not expose that header. Both startup seams reverse exactly. The
unchanged firmware security-policy generator and its adjacent generation-bound
open-lifecycle helper port the pinned SDK HID source.
It verifies exact reversal of all unrelated bytes. The physical component's
configuration guards, SDK installation and default controller are untouched.

The diagnostic configuration selects controller-disabled UART2/H4 at115200,
no RTS/CTS, UART0 console and persistent guest NVS. `prepare.py --policy Strict`
is the default: Secure Connections only, MITM and encrypted/authenticated,
bonded keysize16 admission remain the firmware's real checks. The separately
named `--policy Compatible` preserves the actual firmware policy and standard
ENC/ID key-distribution configuration: encryption and a genuine stored bond
remain mandatory, with authentication/key-size decisions made by the existing
policy predicate. It does not manufacture a bond or lower the physical default.
Effective Kconfig and actual compiler definitions identify each built policy.
The SDK UART HAL is unchanged. Process-level finite
QMP shutdown does not claim a hot NimBLE/transport deinitialization test.

Source review found that this SDK forces host privacy on ESP32 independently
of Kconfig. The earlier source-only proposal to turn it off was ineffective
and was never compiled. The guest retains the real SDK privacy default. The
firmware owner selected standard HCI LE Rand backed by QEMU's established
entropy API for its fresh-store startup; no local-IRK hook, host/HAL patch or
constant production randomness is allowed. The model's Rand command and an
actual guest result remain separate gates. Public-address discovery here
does not qualify privacy/RPA/identity resolution or first-pair SMP.

Each case boots a separate pristine ordinary-ROM/raw-MTD image. The console
accepts one store selection while READY: `0` matching public fixture, `1`
missing record, `2` wrong fixture, `3` unauthenticated store record or `4`
an intentionally inconsistent SC/keysize15 record. That last case is a Strict
negative, not a valid short legacy bond, and Compatible mode excludes it.
The fixture's octets are deliberately public test data. Standard
`ble_store_write_peer_sec` and subsequent genuine host lookup/re-encryption
execute; no host callback or successful initialization is fabricated. Never
load a real bond or erase NVS to hide an error. `s` invokes the real ten-second
scan, `c` opens the fixed synthetic peer through `esp_hidh_dev_open`, `d`
requests the normal disconnect, and `q` prints aggregate input receipts.
The generated application never prints addresses, passkeys or raw input.
The controller persists only whitelisted aggregate receipts, numeric security
status and assertion identity; unknown logs and panic register/stack values
remain out of its durable console log.
Its default TCP console preserves earlier cases. The explicit
`--console-transport stdio` test option instead connects UART0 to the owned
process's anonymous input/output pipes with a single bounded reader. It uses
the documented [QEMU stdio chardev](https://www.qemu.org/docs/master/system/invocation.html#character-device-options)
with signals disabled and leaves UART1/UART2 unchanged. Actual pipe EOF,
child exit and reader join remain independent requirements; a TCP reset is
never relabelled EOF. This test transport does not alter the SDK UART HAL.

After a deliberate whole-system reset, `r` performs a read-only restoration of
only the exact matching public fixture's active security fields. It neither
overwrites nor erases NVS and rejects missing or unexpected records. Fresh
`0`–`4` cases still reject all preexisting peer records. The positive lifecycle
witness must observe cleared input after normal ROM reboot, then explicitly
restore, scan/connect and decode reports again through the real host.

The matching case must discover the report map/reference, subscribe through
real GATT and deliver synthetic press/release/modifier notifications through
the actual firmware decoder/latch. Every negative must remain unable to
admit input. A simulated controller encryption event and public store fixture
prove host admission only. They do not establish first-pair SMP, encryption,
cryptographic correctness, radio/physical keyboard compatibility or full-game
integration. Compilation alone is not a guest result.

Source preparation, SDK compilation and QEMU execution have distinct finite
source/tool/image/ROM-bound proposals and receipts. The parent task preserves
the previous Classic and four-profile/ESP32/C3/S3 regressions. No installed
runtime is replaced. See [the model contract](../../../../docs/BT_BLE_KEYBOARD.md)
for the normative Core/HIDS/HOGP references and the fixture's limits.
