# Wi-Fi receive frame contract

The shared `esp32c3-wifi` model is used by ESP32-C2 and ESP32-C3. Changes in
this contract do not change other chip models, machine defaults, register
layouts, clocks, IRQs or installed runtimes.

A parallel source review checked the other ESP machines. ESP32 and ESP32-S3
instantiate OpenCores wired Ethernet (`hw/xtensa/esp32.c:862` and
`hw/xtensa/esp32s3.c:428`). C5/C6/C61/H2/H4/P4 also instantiate `open_eth`,
not `TYPE_ESP32C3_WIFI`. Their modem devices model clock registers, not packet
Wi-Fi. ESP8266's `hw/timer/esp8266_wdev.c` explicitly provides only a TSF/status
subset, without TX/RX or radio. These paths share neither the frame converter
nor its allocation ownership. This establishes change isolation; it does not
establish Wi-Fi conformance for chips that have no packet Wi-Fi implementation.

The backend carries Ethernet headers without an Ethernet FCS. The existing
action-frame tunnel also carries a four-byte Wi-Fi FCS after its body;
conversion excludes that trailer before queue insertion supplies the synthetic
Wi-Fi FCS. Ordinary data
conversion replaces that header with a 24-byte MAC header and an 8-byte
LLC/SNAP header. The supported nonaggregated, unencrypted frame body has a
2,304-byte limit, including LLC/SNAP. Encapsulated management actions have no
LLC/SNAP header and may carry a 2,304-byte body. Both paths reserve four bytes
for the model's existing synthetic FCS. Security encapsulation, mesh headers
and aggregation are not implemented by this conversion; their overhead is
not an allowance for extra Ethernet data.

The action transmit path sizes its separate Ethernet buffer for the header,
complete management body and Wi-Fi FCS, and rejects nonconforming frame lengths.
Ordinary Ethernet transmit padding and its existing buffer limits are unchanged.

References: IEEE 802.11-2012 sections 8.2.3 and
[8.3.3.1](https://www.ieee802.org/11/email/stds-802-11-editors/pdfPRTmOzMSD_.pdf),
and the [iPXE LLC/SNAP size definitions](https://dox.ipxe.org/group__ieee80211__maxlen.html).
These limits qualify the conversion subset, not complete IEEE 802.11 or RF
conformance. The synthetic FCS bytes retain their existing behavior.

Constructors reject invalid lengths before allocation, input access or
subtraction. Data lengths use `size_t`. Management bodies retain their complete
tail; their length is the MAC header plus the actual body, before FCS insertion.

Receive owns a converted frame until it is transferred to the injection queue.
The queue consumes that ownership even when it drops the frame. All remaining
receive exits share cleanup, and temporary action ACK frames are freed after
their headers are copied. Channel/source/destination filters, ACK status and
timing, C2 DMA starvation behavior and reset semantics are retained.

## Regressions

`tools/test_esp_wifi_frames.py --build <configured-build> --cc <gcc> --output <new-directory>`
compiles the actual frame constructors with test-only allocation accounting.
Both chip layouts run at `-O0` and `-O2`, covering short input, ordinary and
maximum data/action bodies, first-invalid lengths, `SIZE_MAX`, byte preservation
and FCS space. QEMU does not support `NDEBUG` builds; the checks use always-on
failure handling rather than assertions.

The same runner also compiles the production receiver with exact frame
allocation/free accounting, real interface/parser/link helpers and explicit
test stubs for NIC/clock/DMA integration. It checks each action/ACK filter,
unicast ACK cleanup, queue transfer, delivery, reset, C2 DMA starvation and
drop-time ownership. Unexpected machine-setup calls fail the unit test.
Whole-machine behavior is checked separately through qtest, rather than
inferred from the unit stubs.

`tests/esp32_wifi_receive_test.py --qemu <candidate> --bios pc-bios --output <report.json> --temp-root <test-directory>`
checks ordinary Ethernet, maximum data/action bodies, rejection of the first
nonconforming data length, full action tails in both directions and untouched DMA guard bytes on
both actual machines. It uses qtest and loopback sockets, with no guest firmware
or external network. The existing `tests/esp32_wifi_services_test.py` and
`tests/esp32_wifi_apsta_test.py` cover DNS/NTP, configuration, reset, peer
isolation and handshakes on C2/C3.

Use a separate build/output directory. For an offline minimal RISC-V build,
`--disable-download --enable-fdt=internal` selects the already present bundled
FDT source; plain `--enable-fdt` with downloads disabled requests a system
library. Do not run the setup/install scripts to validate a candidate, because
those scripts can replace the repository-local runtime.

The 30 December 2026 bounds correction passed a fresh offline native RISC-V
build with warnings as errors, 206 constructor checks at each of `-O0` and
`-O2`, three receive/transmit test methods with both C2/C3 variants, all twelve
existing service tests and all five existing AP/STA tests. The candidate was
copied to its own test directory before execution; no installed runtime was
activated. These are bounded protocol/model regressions, not firmware or RF
acceptance.

The separate ownership correction passed the same warnings-as-errors build,
387 allocation/receiver harness checks per optimization mode (including the
constructor checks), all four receive/transmit methods on C2/C3, all twelve
service tests and all five AP/STA tests. The four new methods also passed with
Python optimization enabled. Their checks and transport/process operations
remain active. A final SHA-256 comparison covers every file in the repository's
installed `bin/` and `share/` trees; those runtime files were not replaced.
