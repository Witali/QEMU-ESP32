# I2C startup address contract

Status: reviewed for focused source preparation; runtime acceptance is pending.
The primary owner's review accepted the six-file scope with the explicit-mark,
reparenting and remaining-model clarifications below. The retained
PCF DLL milestone predates this contract. Its successful device evidence does
not qualify these new address rules.
The local independent receipt is `windows-i2c-startup-address-contract-review-20261230.json`,
SHA-256 `7c27f36f7cadee95608e817e2b71643fa82db3b492ccebe22cae1b684dce4d75`.

## Interface and timing

Keep normal QOM properties, `I2CSlave`, `I2CBus` and the existing callbacks.
Add one optional `I2CSlaveClass.prepare_address(I2CSlave *, Error **)` callback.
The existing `BusClass.check_address` boundary invokes it after properties have
been set and before adding the endpoint to the bus. It may resolve the effective
address or return an ordinary realization error. It runs during startup
attachment, never during byte transfers. There is no new device architecture,
thread, per-byte dispatch, route scan or address-claim registry.

Expose a small common helper to invoke the optional callback and a helper for
the delivered chips' contiguous low address-strap bits. The latter receives a
fixed base, named `OnOffAuto` strap values and their bounded count. It checks
the base/mask, the chip's permitted address set and consistency with an explicit
address, then publishes the effective address. Keep variant selection in the
PCF8574 model. A missing callback retains legacy model configuration semantics.

Record whether `address` was assigned explicitly with one internal I2C-slave
flag. Delegate the existing uint8 property getter/setter behavior; keep its type,
default metadata, parsing and after-realize restriction. Class default property
initialization precedes instance initialization in this pinned QOM source:
clear only the initial default mark during I2C instance-init, before globals and
CLI/board assignments. Mark the established `i2c_slave_set_address` API as an
assignment too, without adding live validation or changing its signature.
Do not confuse an explicit zero with an omitted address.
Publishing a derived address must not set the explicit mark. Re-preparing an
unrealized device after changing its straps must use the new strap values.

Preparation skips already-realized devices, including socket proxies. Reparent
checks retain their existing child, private bus, GPIO, frontend, VMState and live
protocol state. A rejected collision leaves the old bus attachment and address
unchanged. Only a prior unrealized prepared socket child may be replaced. A
caller retaining a failed root also retains its owned child; cleanup acceptance
must release that root and observe actual finalization, not infer it from an
error return alone.

These internal class/instance header changes require a paired core/provider
rebuild. The host executable digest does not independently attest that arbitrary
replacement headers are compatible. Use the exact configured header/tool set.

## Delivered model properties

| Model | Startup properties | Permitted effective 7-bit addresses | Omitted address |
| --- | --- | --- | --- |
| PCF8575 | `a0`, `a1`, `a2`: `auto/on/off` | `0x20..0x27` | `0x20` plus explicitly selected strap bits |
| PCF8574 | Same straps; `variant=auto/pcf8574/pcf8574a` | Standard `0x20..0x27`; A `0x38..0x3f` | Standard base with selected straps; explicit A variant uses A base |
| SSD1306 | `sa0`: `auto/on/off` | `{0x3c,0x3d}` | `0x3c` plus SA0 |

For an explicit permitted address, unspecified straps follow its low bits.
Specified straps must agree. Invalid ranges, conflicting straps, invalid enum
values and a fixed variant with an incompatible address are errors. PCF8574's
default `auto` variant infers the A base from an existing valid A-range address,
preserving legacy selections such as 0x3f. Without an explicit address, `auto`
uses the standard base. Keep each original QOM type name and byte/reset/IRQ/
VMState behavior. The effective address remains the ordinary `address` property.

The encodings are chip-specific: PCF uses `base | A2<<2 | A1<<1 | A0`, whereas
SSD1306 uses `0x3c | SA0`. They are startup configuration inputs, not live GPIO
readdressing. Fixed source references:

- [PCF8575 product specification, 7 April 1999](https://www.nxp.com/docs/en/data-sheet/PCF8575.pdf),
  section 7.2/Figure 8, page 8.
- [PCF8574/PCF8574A Rev. 5, 27 May 2013](https://www.nxp.com/docs/en/data-sheet/PCF8574_PCF8574A.pdf),
  section 7.1/Tables 4-5, pages 5-6.
- [SSD1306 Rev. 1.1, April 2008](https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf),
  section 8.1.5, pages 19-20.

## Duplicate primary addresses

After preparation, compare the effective nonzero 7-bit primary address with
siblings on the same actual `I2CBus`. Reject a match before inserting the new
child, in either construction order and across model types. Skip the same
object during a reparent check. Equal addresses on separate bus objects remain
valid. Include the conflicting device/address/bus in the ordinary error.

Preserve legacy zero/general-call and out-of-7-bit unconfigured/sentinel values
for models without a new policy. Delivered model policies reject those values.
Legal-set policies in this change cover PCF8574/PCF8574A, PCF8575 and SSD1306
only. The remaining I2C model inventory retains its prior range semantics; this
is not full per-chip address validation across QEMU.
See the [remaining policy inventory](../i2c-address-policies.md).
The full current `hw` source search finds only PCA954x overriding
`match_and_add`: it allocates active-transfer nodes and recurses through enabled
child buses. Do not call it as a pure configuration predicate. Compare a mux's
own primary address, preserve child-bus isolation and existing general-call/
transfer behavior. Startup sibling checks do not qualify collisions created by
later mux-channel changes or future custom alias-address models. Those require
their own explicit contract, rather than invented equivalence.

## ESP I2C socket ownership and consistency

Prepare the real owned child before accepting the root `esp-i2c-module` endpoint.
The current wrapper always calls `i2c_slave_new(model, outer_address)` and then
applies child properties, which can produce a root/child disagreement.

The new order is:

1. Validate the physical endpoint model and create an owned, unrealized child.
2. Apply an explicitly configured outer address after child globals, preserving
   the existing precedence. Apply the typed child JSON properties once, noting
   whether that JSON explicitly supplied `address`.
3. Reject a conflicting inner/outer per-instance address. Resolve the child's
   chip policy and publish exactly its effective address to the root proxy.
4. Retain the prepared child through the ordinary QOM child property, dropping
   its creation reference on all paths. Create the private socket bus and
   realize that child only after root address validation succeeds.

The existing SPI property application keeps its behavior; any optional tracking
output is unused there. Do not double-unref a transferred creation reference.
Reject a socket-as-endpoint recursion rather than constructing an unbounded
proxy chain. Keep I2C event/send/receive and live GPIO route decisions unchanged.

The actual SSD1306 source creates its console only during realize, after
geometry checks. PCF8575 creates GPIO descriptors in instance-init and PCF8574
does so in realize. Address-error cleanup must release the owned child and any
GPIO descriptors before allocating new private bus/VMState/frontend resources.
Do not turn this into an unverified claim about every legacy realization error.

## Exact source scope and acceptance

Shared implementation: `include/hw/i2c/i2c.h`, `hw/i2c/core.c`,
`hw/gpio/pcf8574.c`, `hw/gpio/pcf8575.c`, `hw/display/ssd1306.c` and
`hw/ssi/esp_module.c`. Tests: `tests/unit/test-i2c-address.c`,
`tests/unit/meson.build` and `tools/test_i2c_startup_addresses.py`. Documentation
and the plan record actual outcomes. No controller MMIO, clock, IRQ, pin-matrix
or unrelated model implementation is changed by this source scope.

Required checks use ordinary always-on code:

- Defaults, all PCF strap combinations, PCF standard/A ranges, both SSD SA0
  values and explicit-address/strap/variant conflicts.
- Explicit zero, 8-bit wire-address confusion, out-of-range values and unknown
  or mistyped settings, with the intended diagnostic after a valid baseline.
- Same-bus duplicates in both orders/across types, separate-bus address reuse,
  valid multiple-instance traffic, unchanged reset/IRQ and existing defaults.
- Direct and ESP-wrapper settings, inner/outer agreement, global-property
  precedence and failed-attachment cleanup with no stale bus child/owned child.
  Use the existing qdev unit linkage for a targeted in-process cleanup test;
  actual DLL devices remain the delivery/runtime acceptance, not a dummy model.
- Preserved legacy general-call and mux-child-bus behavior. Record alias/live
  readdressing limits explicitly.
- Meaningful ESP32, ESP32-C3 and ESP32-S3 regressions before integration, and
  the actual default-off/built-in paths. Bind the newly merged RGB/GDMA source
  authority in every current-tree build; old retained evidence is not reused as
  new-tree runtime qualification.

No build, native test, guest, runtime installation or integration is admitted by
this source contract. Freeze one concrete finite current-tree family after the
shared review and source/tests are complete; reuse the qualified owner and
fresh resource/capture/HOLD guards.
