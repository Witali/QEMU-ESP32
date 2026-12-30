# I2C startup address policies

The current change adds chip-specific startup legal sets for `pcf8574`
(standard and A variants), `pcf8575` and `ssd1306`. Their properties and ranges
are specified in the [reviewed contract](plans/I2C_STARTUP_ADDRESS_CONTRACT.md).
Source preparation is complete; compiled/runtime acceptance is pending.

All nonzero 7-bit primary addresses are checked for direct sibling collisions
on an actual bus. Equal addresses on distinct buses remain valid. Legacy zero
and out-of-7-bit sentinel values are retained for other models. This common
check does not establish their silicon legal ranges, aliases, dynamic address
changes or collisions caused by later mux-channel changes.

The following inventory is by implementation family, including subclasses in
the indicated files. It records the source scope of pending legal-set policies;
it does not infer equivalent address encodings from shared peripheral names.
Existing model-specific checks remain in place.

| Implementation family / source under `hw/` | Added legal-set policy |
| --- | --- |
| `gpio/pcf8574.c` | Standard `0x20..0x27`, A `0x38..0x3f`; A0/A1/A2 and variant consistency |
| `gpio/pcf8575.c` | `0x20..0x27`; A0/A1/A2 consistency |
| `display/ssd1306.c` | `0x3c/0x3d`; SA0 consistency |
| `ssi/esp_module.c` I2C socket | Delegate to its physical endpoint; root/child address agreement |
| `audio/wm8750.c` | Pending; legacy configuration retained |
| `tpm/tpm_tis_i2c.c` | Pending; legacy configuration retained |
| `gpio/pca9552.c`, `gpio/pca9554.c` | Pending; legacy configuration retained |
| `rtc/m41t80.c`, `rtc/ds1338.c` | Pending; legacy configuration retained |
| `nvram/eeprom_at24c.c`, `i2c/smbus_eeprom.c` | Pending; legacy configuration retained |
| `display/i2c-ddc.c`, `display/sii9022.c`, `display/ssd0303.c` | Pending; legacy configuration retained |
| `sensor/tmp105.c`, `sensor/tmp421.c` and its variants | Pending; legacy configuration retained |
| `sensor/lsm303dlhc_mag.c`, `sensor/emc141x.c` and its variants, `sensor/dps310.c` | Pending; legacy configuration retained |
| `misc/axp2xx.c` and its variants | Pending; legacy configuration retained |
| `ipmi/smbus_ipmi.c` | Pending; legacy configuration retained |
| `i2c/i2c_mux_pca954x.c` and its variants | Primary collision check only; child buses remain distinct; live channel visibility is outside this startup policy |
| `i2c/aspeed_i2c.c` internal slave | Pending; live controller address-setting behavior retained |
| `misc/i2c-echo.c` test endpoint | Legacy configuration retained |
| `i2c/smbus_slave.c` abstract helper | No silicon range inferred; its concrete endpoints require their own policy |
| `i2c/pmbus_device.c` abstract helper | No silicon range inferred; concrete PMBus endpoints below remain pending |
| `sensor/adm1266.c`, `sensor/adm1272.c`, `sensor/isl_pmbus_vr.c` variants, `sensor/max31785.c`, `sensor/max34451.c` | Pending; legacy configuration retained |

The inventory follows the current direct `TYPE_I2C_SLAVE` / `TYPE_SMBUS_DEVICE`
parents and concrete PMBus families. Future additions or new alias matchers must
update it with their own datasheet-backed policy before claiming range coverage.
Only the existing PCA954x family overrides `match_and_add` in this source tree;
that transfer matcher is not used as a configuration query.

ESP32 and ESP32-C3 have actual exposed external I2C buses in the current machine
models. ESP32-S3 does not currently attach such a controller/bus. Its required
shared-core regression uses its existing supported machine/peripheral suite;
this change adds no S3 controller or routing claim.
