# Strict ESP-IDF metadata validation

`tools/sdkconfig_aliases.py` reads the narrow deprecated-alias form observed in
the retained ESP-IDF 6.1.1 standalone HID build. It does not turn duplicate
configuration entries into a general last-value-wins policy.

For a repeated symbol, all of these conditions are required:

- Exactly two equal assignments occur inside the one deprecated-options section.
- The symbol is a legacy Wi-Fi or Wi-Fi mbedTLS alias declared by the selected
  SDK's `components/esp_wifi/sdkconfig.rename`.
- Its canonical `CONFIG_ESP_WIFI_*` setting occurs once and has the same value.
- The generated header defines the alias once, pointing to that exact canonical
  name, and defines the canonical value once with the matching value.
- The caller has not marked the symbol as a protected configuration selection.

Conflicts, unknown aliases, primary-section duplicates, additional repetitions,
ambiguous rename entries, duplicate header definitions and alias cycles fail.
Unique entries retain the original reader contract.

The caller must bind the SDK rename file to its trusted source manifest before
passing its text to `parse`. It must also bind the actual generated header and
configuration, pass its required and forbidden settings as `protected`, and
retain the remaining target, security, ABI, dependency and product checks.
This parser alone does not authenticate a build or establish runtime acceptance.

Run the pure controls with:

```sh
python -B tests/unit/test-sdkconfig-aliases.py
python -O -B tests/unit/test-sdkconfig-aliases.py
```

## Response-file provenance

Compiler response files require their own source-bound validation. For the
retained SDK, `components/soc/project_include.cmake` adds the ESP32/Xtensa
flags, `components/esp_libc/project_include.cmake` selects the modified picolibc
specs and errno define, and the SDK root selects the C++ RTTI branch.
`tools/cmake/toolchain_flags.cmake` removes/re-appends matching tokens when
updating response files. A validator must reflect that generated order rather
than a different build's assumed order.

Require the exact selected tokens and specs path, unchanged pinned generator
sources, and the actual compiler/configuration branch. Do not accept arbitrary
extra flags, nested response files, specs overrides or an unordered set merely
to make a metadata check pass.

## Requalifying an existing image

Keep the original producer verdict unchanged when its compiler/tool children
succeed but a metadata reader fails. A separate file-only qualification can
validate the unchanged products with the corrected reader. Bind the original
plan, tool ledger, natural process closure, source/settings, complete products,
SDK inventory and before/after hashes. Report the corrected target verdict
separately from the producer verdict and the later firmware runtime result.
No rebuild or runtime acceptance is implied by a successful parser test.

The [collected standalone HID target check](validation/media-sdk-target-requalification-20261229.json)
passes all remaining target gates on the unchanged image, with independent
input/product/SDK collection and no compiler or SDK build. The original
producer remains metadata-negative. The separate genuine NimBLE-to-LCD runtime
gate is still required before promoting the Consumer/System fixture.
