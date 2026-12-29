# ESP8266 UART diagnostic timestamps

The per-device `trace-timestamps` property defaults to false. It logs only a
newline accepted by an open host character backend, excluding loopback and
discarded output. The timestamp is `QEMU_CLOCK_VIRTUAL` in nanoseconds; it is
not physical UART serialization, a baud measurement or a hardware register.
No shared clock, MMIO field, IRQ, FIFO behavior or other chip model changes.

Use an explicit private-device global with the usual QEMU log options:

```
-global driver=esp8266.uart,property=trace-timestamps,value=on
-d guest_errors -D uart-timing.log
```

Diagnostic records distinguish the ordinary UART and the TX-only UART. They
contain no transmitted payload. A file-backed console allows line order to
be correlated with these virtual timestamps without polling guest counters.
The default profile performs no diagnostic clock read or log call.

The retained-topic [qualification](validation/esp8266-uart-diagnostics-qualification-20261228.json)
passes 52 C tests, 252 SPI transfers, seventeen controller cases and the real
synthetic NMI/W1C/RFI3 path. The added test checks default-off behavior, exact
0/1234567 ns timestamps, both UART tags, unchanged backend bytes and excluded
loopback. Its first LF-only Windows assertion is retained privately; the
test-only CRLF normalization preserves all exact timestamp assertions.

The later [complete SDK restart qualification](ESP8266_RESTART.md) includes a
fresh shared-CPU build and affected existing-model regressions. This synthetic
UART result and the separate physical reference retain their original scopes;
neither establishes silicon timing or yoRadio acceptance. Historical delay/reset
negatives remain explicit in the forward plan.
