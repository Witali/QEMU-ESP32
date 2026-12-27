# Official HID host diagnostic guest

This separate test adapts ESP-IDF's `examples/bluetooth/esp_hid_host` to the
documented external-controller interface. Source preparation is in progress;
no SDK image or guest result is claimed by this checkpoint. The installed SDK,
physical firmware and installed QEMU are never edited by this test.

The Classic startup overlay now exists in `prepare.py`, with pinned original
example files retained in its fresh output. Its main uses aggregate HID
callbacks, exact synthetic peer selection and an explicit UART0 interaction:
`c <attempt>\n` approves or `r <attempt>\n` rejects the current pending receipt;
`s\n` requests aggregate counts. Approval tokens expire after ten guest seconds,
are invalidated on failed OPEN/AUTH or disconnect, and cannot approve the next
attempt. No demo passkey or automatic acceptance is used. Pure policy controls
cover failure without CLOSE, stale commands, expiration/tick wrap and bounded
decimal parsing. These are interaction tokens, not authentication material.

The first variant is Classic ESP32 with `BT_CONTROLLER_DISABLED`, real
`esp_bluedroid_attach_hci_driver()` before real Bluedroid initialization, and
`BT_BLUEDROID_ESP_COEX_VSC` disabled. The HID host, SDP client and Report Map
parser remain the SDK implementations. A named startup and receipt overlay
will replace vendor-controller initialization and raw example logging. This
is an adapted official example, not an unmodified vendor-controller test.

`main/h4_stream.[ch]` is an allocation-free, externally serialized H4 stream:
four copied TX packets, maximum1696 bytes (the pinned Bluedroid host's
1691-byte ACL capacity plus H4/HCI), retained
offset on zero/short UART writes, and one retained RX event or ACL packet.
Malformed type/length, queue overflow, delivery failure and impossible write
counts are terminal. No payload scanning or silent packet/credit recovery is
allowed. The native fixture uses checks independent of `assert`, including
maximum frames, each invalid type, oversized lengths, partial writes, copying,
queue wrap and coordinated parser reset.

`main/uart2_hci.c` uses the official UART APIs, UART2 at 115200 8N1 without
RTS/CTS, a 4096-byte driver RX ring and a 32-event queue. It does not attach
UART0 or select physical pins. Only the worker owns RX; TX state and aggregate
counters are serialized. UART errors and conservative event-queue saturation
(a full snapshot or at least 32 drained events) are terminal, including when a
hardware-error event could have been dropped behind data events. The worker polls without
an infinite UART wait and yields every tick. Shutdown requests a stop and
waits at most two seconds; it never forcibly deletes a task inside an SDK host
callback. `test_uart2_quiesce()` joins the producer while the host callback
target is still alive. One lifecycle owner serializes these calls. Keep the
transport alive through genuine `esp_bluedroid_disable()` completion, then
quiesce before `esp_bluedroid_deinit()` frees HAL queues. Driver detach then precedes final UART
resource deletion. The initial guest uses whole-system reset/quit; a complete
hot host shutdown sequence is not yet qualified. A timeout retains its
resources for explicit failure collection.

Reset qualification initially uses a whole disposable guest/system reset,
with the QEMU controller, UART FIFO and guest parser reset together. A chardev
reset alone does not flush the UART FIFO. UART0 remains console; normal
physical VHCI and the separately owned MiniBoot UART2 adapter are unchanged.

New explicit QEMU fixtures will provide Classic SDP/Report HID and BLE HIDS.
The four already qualified profiles remain compatibility controls. Classic
SDP needs bounded search/attribute/continuation transactions and truthful HID
and Device ID records; the interrupt channel in Report Protocol does not use
the existing Boot-only admission rule. Existing Boot profiles retain their
SET_PROTOCOL acknowledgment ordering and Bluetooth Report ID prefix.

BLE HIDS needs its Report Map, HID Information, Control Point, Protocol Mode,
Report/Report Reference, Boot input/output, Battery and Device Information
attributes. HIDS values omit the Bluetooth HIDP Report ID prefix. Its security
gate must remain active. Any positive re-encryption fixture will use explicitly
public synthetic pre-provisioned state in a disposable guest store and normal
host store lookup/security initiation. Missing/wrong state must reject. That
tests simulated store/controller admission, not SMP, cryptography, link-layer
encryption or radio interoperability. No production bond/key or user input is
permitted; no real host Bluetooth access is involved.

The next workloads require fresh exact source/SDK/tool/image pins, finite
owners and resource coordination. Previous native/build grants are not reused.
First unsupported commands, negative cases and launcher failures are retained.

References: [ESP-IDF HID Host](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32/api-reference/bluetooth/esp_hidh.html),
[official host-only UART example](https://github.com/espressif/esp-idf/tree/v6.1.1/examples/bluetooth/bluedroid/bluedroid_host_only/bluedroid_host_only_uart),
[Core SDP](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-60/out/en/host/service-discovery-protocol--sdp--specification.html),
[HID1.1.2](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/hid_v1-1-2_1761240898/HID_v1.1.2/out/en/index-en.html),
[HOGP1.0](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/HOGP_v1.0/out/en/index-en.html).
