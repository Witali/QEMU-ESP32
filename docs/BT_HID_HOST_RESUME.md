# Paused official HID host work

Paused at the human's request to prioritize the physical Bluetooth keyboard
test. No new implementation, experiment, build or guest follows this checkpoint.
Installed QEMU, consumer runtimes, the SDK and physical firmware are unchanged.

Branch: `codex/esp-hid-host-qemu`, dependency base
`d6ba7293aaf068bcefbc821200d52b88f5c09290` from the retained qualified profile
topic. That dependency is not a claim of profile integration into main.
Implementation/test checkpoint: `7396fed3b062a7ee490daf03a160b82d9dd0a8b0`.

## Actual collected result

Native03 completed naturally with exit0, no timeout, zero remaining Job
processes and all3373 frozen inputs unchanged. Ten strict GNU C11/O2/
Wall/Wextra/Werror/pedantic/static compiles succeeded. Ordinary and NDEBUG
each collected these positive baselines:

| Suite | Collected checks |
| --- | --- |
| Bounded H4 transport, including1691-byte ACL backing | 30690 |
| Explicit association-token lifetime/parser | 33 |
| Existing keyboard18 groups | 14401 |
| Existing profiles15 groups | 5552 |
| New SDP/error/Report3 groups | 2360 |

The model context is11080 bytes. All ten native products and the complete
receipt/log remain in the ignored task-local `.build/hid-native03` capsule.

Four intentionally failing wire controls also matched exactly, two per mode:

- `boot-declaration`: assembled SDP says Boot1, VirtualCable0, Reconnect0,
  violating HID1.1.2 section5.3.4.12.
- `report-only-boot`: SET_PROTOCOL(Boot) currently succeeds with status0,
  contradicting the proposed Report-only fixture boundary.

These are demonstrated remaining defects, not an accepted SDK/model release.
Their source has deliberately not been corrected after the pause instruction.
Native01/02 were withdrawn and never executed. SDK01 is only a prepared,
unreleased source/tool capsule: no SDK compiler, firmware image, QEMU guest,
new full QEMU build or ESP32/C3/S3 regression has run for this scope. Both
owned preparation/native sessions have been collected; no actor remains.
HIDS is researched but unimplemented.

## Resume boundary

QEMU main's source review agreed a narrow first official-example witness:
generic diagnostic HID, Report Protocol, keyboard-usage parser data, with no
conformant keyboard/Boot/virtual-cable/reconnect claim. Align the new fixture's
name/capabilities, CoD, SDP subclass and Boot flag; explicitly reject Boot.
The original SDK discovery filter accepts Peripheral major class and needs
no widening. Preserve existing keyboard/mouse Boot behavior. A fully conformant
keyboard would instead need the advertised virtual-cable/reconnect behavior.

First resume step: correct only that demonstrated new-profile boundary and
run a fresh finite native confirmation including both wire controls as
positives. Then qualify the1696-byte external UART2 adapter and actual adapted
`esp_hid_host` image separately, preserving the first real unsupported HCI
startup result. Real Bluedroid/HID/SDP code and explicit association approval
must remain; no manufactured successful initialization or SDK callback.
BLE HIDS/store re-encryption needs its own source and negative controls,
without disabling host security or claiming SMP/cryptographic interoperability.

The prepared SDK capsule is not released by this note. Resume coordination
with QEMU main, the firmware owner and PowerManga main before new workload;
the latter retains all physical/COM ownership. No merge into main, install,
consumer replacement or device operation is authorized by this checkpoint.
